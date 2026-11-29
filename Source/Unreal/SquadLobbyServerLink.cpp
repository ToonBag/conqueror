#include "SquadLobbyServerLink.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadLobbyServer, Log, All);

namespace
{
	constexpr double BeatInterval = 1.0;
	constexpr double RetryInterval = 5.0;
}

bool USquadLobbyServerLink::ShouldCreateSubsystem(UObject* Outer) const
{
	return IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void USquadLobbyServerLink::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FParse::Value(FCommandLine::Get(), TEXT("-Lobby="), Url) || Url.IsEmpty())
	{
		return; // A plain server (playtests, LocalMultiplayer.ps1): anyone may join.
	}
	Url.RemoveFromEnd(TEXT("/"));
	if (Url.StartsWith(TEXT("ws://")))
	{
		Url = TEXT("http://") + Url.Mid(5);
	}
	FParse::Value(FCommandLine::Get(), TEXT("-LobbyKey="), Key);
	FParse::Value(FCommandLine::Get(), TEXT("-LobbyAddress="), PublicAddress);
	FParse::Value(FCommandLine::Get(), TEXT("-port="), Port);
	bActive = true;
	SetCVar(TEXT("squad.MinPlayers"), 1); // Idle: nobody can join without a ticket, so no match starts.
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USquadLobbyServerLink::Tick), 0.2f);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &USquadLobbyServerLink::OnPostLoadMap);
	UE_LOG(LogSquadLobbyServer, Log, TEXT("Matchmade server: taking matches from the lobby service at %s (port %d)."), *Url, Port);
}

void USquadLobbyServerLink::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	Super::Deinitialize();
}

USquadLobbyServerLink* USquadLobbyServerLink::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USquadLobbyServerLink>() : nullptr;
}

const FLobbyAssignedPlayer* USquadLobbyServerLink::FindTicket(const FString& Ticket) const
{
	if (!Assignment.IsSet() || Ticket.IsEmpty())
	{
		return nullptr;
	}
	return Assignment->Players.FindByPredicate([&](const FLobbyAssignedPlayer& P) { return P.Ticket == Ticket; });
}

double USquadLobbyServerLink::GetSecondsSinceReady() const
{
	return State == EState::InMatch ? FPlatformTime::Seconds() - ReadyAt : -1.0;
}

void USquadLobbyServerLink::SetCVar(const TCHAR* Name, int32 Value)
{
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		Var->Set(Value, ECVF_SetByCode);
	}
}

bool USquadLobbyServerLink::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	if (bRequestInFlight || Now < NextBeatAt)
	{
		return true;
	}
	if (State == EState::Unregistered)
	{
		Register();
	}
	else
	{
		Heartbeat();
	}
	return true;
}

void USquadLobbyServerLink::Register()
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetNumberField(TEXT("port"), Port);
	FString Build;
	if (const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("squad.BuildId")))
	{
		Build = Var->GetString();
	}
	Body->SetStringField(TEXT("build"), Build);
	if (!PublicAddress.IsEmpty())
	{
		Body->SetStringField(TEXT("address"), PublicAddress);
	}
	Post(TEXT("/servers/register"), Body, [this](int32 Code, TSharedPtr<FJsonObject> Reply)
	{
		if (Code == 200 && Reply.IsValid() && Reply->TryGetStringField(TEXT("server"), ServerId))
		{
			UE_LOG(LogSquadLobbyServer, Log, TEXT("Registered with the lobby service as %s."), *ServerId);
			State = Assignment.IsSet() ? EState::InMatch : EState::Idle;
			NextBeatAt = 0.0;
		}
		else
		{
			UE_LOG(LogSquadLobbyServer, Warning, TEXT("Lobby registration failed (HTTP %d); retrying."), Code);
			NextBeatAt = FPlatformTime::Seconds() + RetryInterval;
		}
	});
}

void USquadLobbyServerLink::Heartbeat()
{
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("server"), ServerId);
	Post(TEXT("/servers/heartbeat"), Body, [this](int32 Code, TSharedPtr<FJsonObject> Reply)
	{
		NextBeatAt = FPlatformTime::Seconds() + BeatInterval;
		if (Code == 404)
		{
			UE_LOG(LogSquadLobbyServer, Warning, TEXT("The lobby service doesn't know this server; registering again."));
			State = EState::Unregistered;
			NextBeatAt = 0.0;
			return;
		}
		if (Code != 200 || !Reply.IsValid())
		{
			NextBeatAt = FPlatformTime::Seconds() + RetryInterval;
			return;
		}
		const TSharedPtr<FJsonObject>* AssignmentJson = nullptr;
		if (Reply->TryGetObjectField(TEXT("assignment"), AssignmentJson) && AssignmentJson && AssignmentJson->IsValid())
		{
			const FString MatchId = (*AssignmentJson)->GetStringField(TEXT("match"));
			if (MatchId != FinishedMatchId && (!Assignment.IsSet() || Assignment->MatchId != MatchId))
			{
				ApplyAssignment(**AssignmentJson);
			}
		}
		else if (State == EState::Loading)
		{
			// Called off before we were ready (a party changed, or we were too slow).
			UE_LOG(LogSquadLobbyServer, Log, TEXT("Match %s was called off; back to idle."), *Assignment->MatchId);
			Assignment.Reset();
			State = EState::Idle;
			SetCVar(TEXT("squad.MinPlayers"), 1);
		}
	});
}

void USquadLobbyServerLink::ApplyAssignment(const FJsonObject& Json)
{
	FLobbyAssignment A;
	A.MatchId = Json.GetStringField(TEXT("match"));
	A.Mode = Json.GetStringField(TEXT("mode"));
	A.Map = Json.GetStringField(TEXT("map"));
	A.PerSide = FMath::Max(1, static_cast<int32>(Json.GetNumberField(TEXT("perSide"))));
	for (const TSharedPtr<FJsonValue>& V : Json.GetArrayField(TEXT("players")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FLobbyAssignedPlayer P;
		P.Id = O->GetStringField(TEXT("id"));
		P.Name = O->GetStringField(TEXT("name"));
		P.Team = static_cast<int32>(O->GetNumberField(TEXT("team")));
		P.Ticket = O->GetStringField(TEXT("ticket"));
		A.Players.Add(P);
	}
	UE_LOG(LogSquadLobbyServer, Log, TEXT("Match %s (%s): %d player(s), %d squad(s) per side, map %s. Loading it."),
		*A.MatchId, *A.Mode, A.Players.Num(), A.PerSide, *A.Map);
	// One squad per player on the larger side (bots run the rest); start once all of them are in (or see ASquadGameMode).
	SetCVar(TEXT("squad.SquadsPerTeam"), A.PerSide);
	SetCVar(TEXT("squad.MinPlayers"), A.Players.Num());
	const FString Map = A.Map;
	Assignment = MoveTemp(A);
	State = EState::Loading;
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		World->ServerTravel(Map, /*bAbsolute*/ true);
	}
}

void USquadLobbyServerLink::OnPostLoadMap(UWorld* World)
{
	if (State != EState::Loading || !World || World->GetGameInstance() != GetGameInstance() || !Assignment.IsSet())
	{
		return;
	}
	const FString MatchId = Assignment->MatchId;
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("server"), ServerId);
	Body->SetStringField(TEXT("match"), MatchId);
	State = EState::InMatch;
	ReadyAt = FPlatformTime::Seconds();
	Post(TEXT("/servers/ready"), Body, [this, MatchId](int32 Code, TSharedPtr<FJsonObject>)
	{
		UE_LOG(LogSquadLobbyServer, Log, TEXT("Reported ready for match %s (HTTP %d)."), *MatchId, Code);
	});
}

void USquadLobbyServerLink::OnMatchOver()
{
	if (!Assignment.IsSet())
	{
		return;
	}
	const FString MatchId = Assignment->MatchId;
	FinishedMatchId = MatchId;
	UE_LOG(LogSquadLobbyServer, Log, TEXT("Match %s over: sending everyone back to the lobby."), *MatchId);
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("The match is over.")));
			}
		}
	}
	TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("server"), ServerId);
	Body->SetStringField(TEXT("match"), MatchId);
	Post(TEXT("/servers/finished"), Body, [MatchId](int32 Code, TSharedPtr<FJsonObject>)
	{
		UE_LOG(LogSquadLobbyServer, Log, TEXT("Reported match %s finished (HTTP %d)."), *MatchId, Code);
	});
	Assignment.Reset();
	State = EState::Idle;
	SetCVar(TEXT("squad.MinPlayers"), 1);
}

void USquadLobbyServerLink::Post(const FString& Path, const TSharedRef<FJsonObject>& Body, TFunction<void(int32, TSharedPtr<FJsonObject>)> OnDone)
{
	FString Text;
	FJsonSerializer::Serialize(Body, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("X-Server-Key"), Key);
	Request->SetContentAsString(Text);
	Request->SetTimeout(5.f);
	bRequestInFlight = true;
	TWeakObjectPtr<USquadLobbyServerLink> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda([WeakThis, OnDone = MoveTemp(OnDone)](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		WeakThis->bRequestInFlight = false;
		const int32 Code = bOk && Response.IsValid() ? Response->GetResponseCode() : 0;
		TSharedPtr<FJsonObject> Reply;
		if (Code == 200 && Response.IsValid() && !Response->GetContentAsString().IsEmpty())
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Reply);
		}
		OnDone(Code, Reply);
	});
	Request->ProcessRequest();
}
