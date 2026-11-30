#include "SquadLobbySubsystem.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/IConsoleManager.h"
#include "IWebSocket.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "WebSocketsModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadLobby, Log, All);

namespace
{
	const TCHAR* const ConfigSection = TEXT("/Script/Unreal.SquadLobby");
	constexpr double ReconnectDelay = 5.0;
	constexpr int32 MaxNotices = 20;

	/** The build ID the playtest launcher passes (-BuildId=, or ?Build= on the start URL); empty in development. */
	FString ClientBuildId()
	{
		FString Build;
		if (FParse::Value(FCommandLine::Get(), TEXT("-BuildId="), Build))
		{
			return Build;
		}
		const FString Cmd = FCommandLine::Get();
		const int32 At = Cmd.Find(TEXT("?Build="));
		if (At != INDEX_NONE)
		{
			int32 End = At + 7;
			while (End < Cmd.Len() && !FChar::IsWhitespace(Cmd[End]) && Cmd[End] != TEXT('?') && Cmd[End] != TEXT('"'))
			{
				++End;
			}
			return Cmd.Mid(At + 7, End - At - 7);
		}
		return FString();
	}

	FLobbyPlayer ReadPlayer(const FJsonObject& O)
	{
		FLobbyPlayer P;
		P.Id = O.GetStringField(TEXT("id"));
		P.Name = O.GetStringField(TEXT("name"));
		P.Rank = O.GetStringField(TEXT("rank"));
		P.Status = O.GetStringField(TEXT("status"));
		P.Elo = static_cast<int32>(O.GetNumberField(TEXT("elo")));
		return P;
	}

	USquadLobbySubsystem* FromWorld(UWorld* World)
	{
		return World ? USquadLobbySubsystem::Get(World) : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs CmdSignIn(TEXT("squad.Lobby.SignIn"), TEXT("Signs in to the lobby service as <name>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USquadLobbySubsystem* Lobby = FromWorld(World); Lobby && Args.Num() > 0)
			{
				Lobby->SignIn(Args[0]);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdLobby(TEXT("squad.Lobby"),
		TEXT("Lobby dev command: invite <name> | accept | decline | leave | kick <name> | queue <opens|ranked> [map|any] | map <map|any> | cancel"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (USquadLobbySubsystem* Lobby = FromWorld(World))
			{
				Lobby->RunCommand(FString::Join(Args, TEXT(" ")));
			}
		}));
}

bool USquadLobbySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void USquadLobbySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FParse::Value(FCommandLine::Get(), TEXT("-Lobby="), LobbyUrl) && GConfig)
	{
		GConfig->GetString(ConfigSection, TEXT("LobbyUrl"), LobbyUrl, GGameIni);
	}
	if (LobbyUrl.IsEmpty())
	{
		LobbyUrl = TEXT("ws://127.0.0.1:7350");
	}
	LobbyUrl.RemoveFromEnd(TEXT("/"));
	FString Auto;
	if (FParse::Value(FCommandLine::Get(), TEXT("-LobbyAuto="), Auto, /*bShouldStopOnSeparator*/ false))
	{
		Auto.ParseIntoArray(PendingAuto, TEXT(";"));
		for (FString& Cmd : PendingAuto)
		{
			Cmd.TrimStartAndEndInline();
		}
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USquadLobbySubsystem::Tick), 0.25f);
}

void USquadLobbySubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	bWantOnline = false;
	CloseSocket();
	Super::Deinitialize();
}

USquadLobbySubsystem* USquadLobbySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USquadLobbySubsystem>() : nullptr;
}

FString USquadLobbySubsystem::GetSavedName() const
{
	FString Saved;
	if (GConfig)
	{
		GConfig->GetString(ConfigSection, TEXT("PlayerName"), Saved, GGameUserSettingsIni);
	}
	return Saved;
}

void USquadLobbySubsystem::AutoSignIn()
{
	if (bWantOnline)
	{
		return;
	}
	FString CmdName;
	if (FParse::Value(FCommandLine::Get(), TEXT("-PlayerName="), CmdName) && !CmdName.IsEmpty())
	{
		SignIn(CmdName);
		return;
	}
	const FString Saved = GetSavedName();
	if (!Saved.IsEmpty())
	{
		SignIn(Saved);
	}
}

void USquadLobbySubsystem::SignIn(const FString& InName)
{
	const FString Clean = InName.TrimStartAndEnd();
	if (Clean.IsEmpty())
	{
		return;
	}
	if (bWantOnline && Clean == Name && Connection != ELobbyConnection::Refused)
	{
		return;
	}
	Name = Clean;
	if (GConfig)
	{
		GConfig->SetString(ConfigSection, TEXT("PlayerName"), *Name, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	bWantOnline = true;
	CloseSocket();
	Connect();
}

void USquadLobbySubsystem::SignOut()
{
	bWantOnline = false;
	CloseSocket();
	Connection = ELobbyConnection::Offline;
	StatusText = TEXT("Signed out");
	Party = FLobbyParty();
	Invites.Reset();
	Changed();
}

void USquadLobbySubsystem::Connect()
{
	FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	const FString Url = FString::Printf(TEXT("%s/ws?name=%s&build=%s"), *LobbyUrl, *FGenericPlatformHttp::UrlEncode(Name),
		*FGenericPlatformHttp::UrlEncode(ClientBuildId()));
	Socket = FWebSocketsModule::Get().CreateWebSocket(Url, TEXT(""));
	Connection = ELobbyConnection::Connecting;
	StatusText = FString::Printf(TEXT("Connecting to %s"), *LobbyUrl);
	Changed();

	TWeakObjectPtr<USquadLobbySubsystem> WeakThis(this);
	TWeakPtr<IWebSocket> WeakSocket(Socket);
	auto IsCurrent = [WeakThis, WeakSocket]() { return WeakThis.IsValid() && WeakThis->Socket.IsValid() && WeakThis->Socket == WeakSocket.Pin(); };
	Socket->OnConnected().AddLambda([WeakThis, IsCurrent]()
	{
		if (IsCurrent())
		{
			UE_LOG(LogSquadLobby, Log, TEXT("Connected to the lobby service as %s."), *WeakThis->Name);
		}
	});
	Socket->OnConnectionError().AddLambda([WeakThis, IsCurrent](const FString& Error)
	{
		if (!IsCurrent())
		{
			return;
		}
		UE_LOG(LogSquadLobby, Warning, TEXT("Lobby connection failed: %s"), *Error);
		WeakThis->Socket.Reset();
		WeakThis->Connection = ELobbyConnection::Offline;
		WeakThis->StatusText = FString::Printf(TEXT("Can't reach the lobby at %s. Retrying..."), *WeakThis->LobbyUrl);
		WeakThis->ReconnectAt = FPlatformTime::Seconds() + ReconnectDelay;
		WeakThis->Changed();
	});
	Socket->OnClosed().AddLambda([WeakThis, IsCurrent](int32 StatusCode, const FString& Reason, bool bWasClean)
	{
		if (!IsCurrent())
		{
			return;
		}
		UE_LOG(LogSquadLobby, Log, TEXT("Lobby connection closed (%d %s)."), StatusCode, *Reason);
		WeakThis->Socket.Reset();
		if (WeakThis->Connection != ELobbyConnection::Refused)
		{
			WeakThis->Connection = ELobbyConnection::Offline;
			WeakThis->StatusText = TEXT("Lost the lobby connection. Reconnecting...");
			WeakThis->ReconnectAt = FPlatformTime::Seconds() + ReconnectDelay;
		}
		WeakThis->Changed();
	});
	Socket->OnMessage().AddLambda([WeakThis, IsCurrent](const FString& Text)
	{
		if (IsCurrent())
		{
			WeakThis->OnMessage(Text);
		}
	});
	Socket->Connect();
}

void USquadLobbySubsystem::CloseSocket()
{
	if (Socket.IsValid())
	{
		TSharedPtr<IWebSocket> Old = MoveTemp(Socket);
		Socket.Reset();
		Old->Close();
	}
}

void USquadLobbySubsystem::Send(const TSharedRef<FJsonObject>& Message)
{
	if (!Socket.IsValid() || !Socket->IsConnected())
	{
		AddNotice(TEXT("Not connected to the lobby."), TEXT("error"));
		return;
	}
	FString Text;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
	FJsonSerializer::Serialize(Message, Writer);
	Socket->Send(Text);
}

void USquadLobbySubsystem::OnMessage(const FString& Text)
{
	TSharedPtr<FJsonObject> Msg;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Msg) || !Msg.IsValid())
	{
		return;
	}
	const FString Type = Msg->GetStringField(TEXT("t"));
	if (Type == TEXT("welcome"))
	{
		Me = ReadPlayer(*Msg->GetObjectField(TEXT("you")));
		MapPool.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Maps = nullptr;
		if (Msg->TryGetArrayField(TEXT("maps"), Maps))
		{
			for (const TSharedPtr<FJsonValue>& V : *Maps)
			{
				MapPool.Add(V->AsString());
			}
		}
		if (!MapPool.Contains(SelectedMap))
		{
			SelectedMap.Reset();
		}
		Connection = ELobbyConnection::Online;
		StatusText = FString::Printf(TEXT("Signed in as %s"), *Me.Name);
		Invites.Reset();
		NextAutoAt = FPlatformTime::Seconds() + 1.0;
	}
	else if (Type == TEXT("refused"))
	{
		Connection = ELobbyConnection::Refused;
		bWantOnline = false;
		StatusText = Msg->GetStringField(TEXT("reason"));
		AddNotice(StatusText, TEXT("error"));
	}
	else if (Type == TEXT("party"))
	{
		ReadParty(*Msg);
	}
	else if (Type == TEXT("invite"))
	{
		FLobbyInvite Invite;
		Invite.Id = Msg->GetStringField(TEXT("invite"));
		Invite.From = Msg->GetStringField(TEXT("from"));
		Invite.PartySize = static_cast<int32>(Msg->GetNumberField(TEXT("size")));
		Invite.ExpiresAt = FPlatformTime::Seconds() + Msg->GetNumberField(TEXT("seconds"));
		Invites.RemoveAll([&](const FLobbyInvite& I) { return I.Id == Invite.Id; });
		Invites.Add(Invite);
		AddNotice(FString::Printf(TEXT("%s invites you to their party."), *Invite.From));
	}
	else if (Type == TEXT("invite.gone"))
	{
		const FString Id = Msg->GetStringField(TEXT("invite"));
		Invites.RemoveAll([&](const FLobbyInvite& I) { return I.Id == Id; });
	}
	else if (Type == TEXT("notice"))
	{
		AddNotice(Msg->GetStringField(TEXT("text")), Msg->GetStringField(TEXT("level")));
	}
	else if (Type == TEXT("match"))
	{
		OnMatch(*Msg);
	}
	Changed();
}

void USquadLobbySubsystem::ReadParty(const FJsonObject& Msg)
{
	FLobbyParty New;
	New.Id = Msg.GetStringField(TEXT("id"));
	New.LeaderId = Msg.GetStringField(TEXT("leader"));
	New.MaxSize = static_cast<int32>(Msg.GetNumberField(TEXT("max")));
	for (const TSharedPtr<FJsonValue>& V : Msg.GetArrayField(TEXT("members")))
	{
		New.Members.Add(ReadPlayer(*V->AsObject()));
		if (New.Members.Last().Id == Me.Id)
		{
			Me = New.Members.Last();
		}
	}
	const TSharedPtr<FJsonObject>* Queue = nullptr;
	if (Msg.TryGetObjectField(TEXT("queue"), Queue) && Queue && Queue->IsValid())
	{
		New.bQueued = true;
		New.QueueMode = (*Queue)->GetStringField(TEXT("mode"));
		New.QueueState = (*Queue)->GetStringField(TEXT("state"));
		(*Queue)->TryGetStringField(TEXT("map"), New.QueueMap);
		New.QueueStart = FPlatformTime::Seconds() - (*Queue)->GetNumberField(TEXT("seconds"));
		if (Party.bQueued && Party.QueueMode == New.QueueMode)
		{
			New.QueueStart = FMath::Min(New.QueueStart, Party.QueueStart); // Keep the clock steady across updates.
		}
	}
	Party = MoveTemp(New);
}

void USquadLobbySubsystem::OnMatch(const FJsonObject& Msg)
{
	const FString Address = Msg.GetStringField(TEXT("address"));
	const FString Ticket = Msg.GetStringField(TEXT("ticket"));
	FString Url = FString::Printf(TEXT("%s?Ticket=%s?Name=%s"), *Address, *Ticket, *Me.Name);
	const FString Build = ClientBuildId();
	if (!Build.IsEmpty())
	{
		Url += TEXT("?Build=") + Build;
	}
	AddNotice(FString::Printf(TEXT("Match found (%s). Joining %s..."), *Msg.GetStringField(TEXT("mode")).ToUpper(), *Address));
	UE_LOG(LogSquadLobby, Log, TEXT("Match %s ready: travelling to %s"), *Msg.GetStringField(TEXT("match")), *Address);
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (PC)
	{
		PC->ClientTravel(Url, TRAVEL_Absolute);
	}
}

void USquadLobbySubsystem::AddNotice(const FString& Text, const FString& Level)
{
	FLobbyNotice Notice;
	Notice.Text = Text;
	Notice.Level = Level;
	Notice.Time = FPlatformTime::Seconds();
	Notices.Add(Notice);
	if (Notices.Num() > MaxNotices)
	{
		Notices.RemoveAt(0, Notices.Num() - MaxNotices);
	}
	UE_LOG(LogSquadLobby, Log, TEXT("[%s] %s"), *Level, *Text);
	Changed();
}

bool USquadLobbySubsystem::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	if (bWantOnline && !Socket.IsValid() && Now >= ReconnectAt)
	{
		Connect();
	}
	const int32 Before = Invites.Num();
	Invites.RemoveAll([Now](const FLobbyInvite& I) { return I.ExpiresAt < Now; });
	if (Invites.Num() != Before)
	{
		Changed();
	}
	if (Connection == ELobbyConnection::Online && PendingAuto.Num() > 0 && Now >= NextAutoAt)
	{
		const FString Cmd = PendingAuto[0];
		PendingAuto.RemoveAt(0);
		NextAutoAt = Now + 1.5; // Give the service time to answer before the next step.
		UE_LOG(LogSquadLobby, Log, TEXT("LobbyAuto: %s"), *Cmd);
		RunCommand(Cmd);
	}
	return true;
}

// ---------------------------------------------------------------- Actions

void USquadLobbySubsystem::InviteToParty(const FString& InName)
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("party.invite"));
	M->SetStringField(TEXT("name"), InName.TrimStartAndEnd());
	Send(M);
}

void USquadLobbySubsystem::RespondToInvite(const FString& InviteId, bool bAccept)
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("party.respond"));
	M->SetStringField(TEXT("invite"), InviteId);
	M->SetBoolField(TEXT("accept"), bAccept);
	Send(M);
	Invites.RemoveAll([&](const FLobbyInvite& I) { return I.Id == InviteId; });
	Changed();
}

void USquadLobbySubsystem::LeaveParty()
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("party.leave"));
	Send(M);
}

void USquadLobbySubsystem::KickFromParty(const FString& PlayerId)
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("party.kick"));
	M->SetStringField(TEXT("player"), PlayerId);
	Send(M);
}

void USquadLobbySubsystem::JoinQueue(const FString& Mode)
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("queue.join"));
	M->SetStringField(TEXT("mode"), Mode);
	M->SetStringField(TEXT("map"), SelectedMap);
	Send(M);
}

void USquadLobbySubsystem::SetSelectedMap(const FString& MapPath)
{
	const FString New = MapPool.Contains(MapPath) ? MapPath : FString();
	if (New != SelectedMap)
	{
		SelectedMap = New;
		Changed();
	}
}

FString USquadLobbySubsystem::MapDisplayName(const FString& MapPath)
{
	if (MapPath.IsEmpty())
	{
		return TEXT("Any map");
	}
	FString Short = FPackageName::GetShortName(MapPath);
	FString Out;
	for (int32 i = 0; i < Short.Len(); ++i)
	{
		if (i > 0 && FChar::IsUpper(Short[i]) && !FChar::IsUpper(Short[i - 1]))
		{
			Out.AppendChar(TEXT(' '));
		}
		Out.AppendChar(Short[i]);
	}
	return Out;
}

void USquadLobbySubsystem::LeaveQueue()
{
	TSharedRef<FJsonObject> M = MakeShared<FJsonObject>();
	M->SetStringField(TEXT("t"), TEXT("queue.leave"));
	Send(M);
}

void USquadLobbySubsystem::RunCommand(const FString& Command)
{
	TArray<FString> Words;
	Command.ParseIntoArrayWS(Words);
	if (Words.Num() == 0)
	{
		return;
	}
	const FString Verb = Words[0].ToLower();
	const FString Arg = Words.Num() > 1 ? Words[1] : FString();
	if (Verb == TEXT("signin")) { SignIn(Arg); }
	else if (Verb == TEXT("invite")) { InviteToParty(Arg); }
	else if (Verb == TEXT("accept") || Verb == TEXT("decline"))
	{
		if (Invites.Num() > 0)
		{
			RespondToInvite(Invites.Last().Id, Verb == TEXT("accept"));
		}
		else
		{
			// Tests: the invite may still be on its way; try again shortly.
			PendingAuto.Insert(Command, 0);
		}
	}
	else if (Verb == TEXT("leave")) { LeaveParty(); }
	else if (Verb == TEXT("kick"))
	{
		for (const FLobbyPlayer& P : Party.Members)
		{
			if (P.Name.Equals(Arg, ESearchCase::IgnoreCase))
			{
				KickFromParty(P.Id);
			}
		}
	}
	else if (Verb == TEXT("queue") || Verb == TEXT("map"))
	{
		// queue [opens|ranked] [map]  /  map <map>   (map: e.g. SmallHouse or "Small House"; any). "map" only picks,
		// like the PLAY tab's MAP buttons.
		const int32 MapStart = Verb == TEXT("map") ? 1 : 2;
		FString MapArg;
		for (int32 i = MapStart; i < Words.Num(); ++i)
		{
			MapArg += Words[i];
		}
		if (!MapArg.IsEmpty())
		{
			FString Found;
			for (const FString& Path : MapPool)
			{
				if (FPackageName::GetShortName(Path).Equals(MapArg, ESearchCase::IgnoreCase))
				{
					Found = Path;
				}
			}
			SetSelectedMap(Found);
		}
		if (Verb == TEXT("queue"))
		{
			JoinQueue(Arg.IsEmpty() ? TEXT("opens") : Arg.ToLower());
		}
	}
	else if (Verb == TEXT("cancel")) { LeaveQueue(); }
	else if (Verb == TEXT("wait")) { /* LobbyAuto pacing only. */ }
	else
	{
		AddNotice(FString::Printf(TEXT("Unknown lobby command '%s'."), *Verb), TEXT("error"));
	}
}
