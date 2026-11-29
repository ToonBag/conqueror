#include "SquadMenuGameMode.h"

#include "SquadJoinError.h"
#include "SquadLobbySubsystem.h"
#include "SquadLobbyWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"

ASquadMenuGameMode::ASquadMenuGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASquadMenuPlayerController::StaticClass();
	HUDClass = AHUD::StaticClass();
}

ASquadMenuPlayerController::ASquadMenuPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
}

void ASquadMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	// Backdrop camera: the level's "MenuCamera", else one looking down at the middle of the scene.
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("MenuCamera")))
		{
			MenuCamera = *It;
			break;
		}
	}
	if (!MenuCamera)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		MenuCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(-1400.f, -900.f, 900.f), FRotator(-28.f, 33.f, 0.f), Params);
	}
	if (MenuCamera)
	{
		MenuCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		CameraStart = MenuCamera->GetActorLocation();
		CameraStartRot = MenuCamera->GetActorRotation();
		SetViewTarget(MenuCamera);
	}

	LobbyWidget = CreateWidget<USquadLobbyWidget>(this, USquadLobbyWidget::StaticClass());
	if (LobbyWidget)
	{
		LobbyWidget->AddToViewport(0);
	}
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	if (USquadLobbySubsystem* Lobby = USquadLobbySubsystem::Get(this))
	{
		// Why we're back here, if a server refused us or dropped us (GDD §3.4.1).
		if (USquadJoinError* JoinError = const_cast<USquadJoinError*>(USquadJoinError::Get(this)); JoinError && !JoinError->GetMessage().IsEmpty())
		{
			Lobby->AddNotice(JoinError->GetMessage(), TEXT("error"));
			JoinError->Clear();
		}
		Lobby->AutoSignIn();
	}
}

void ASquadMenuPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!MenuCamera || !IsLocalController())
	{
		return;
	}
	// A slow sway, like a camera on a diorama turntable: a couple of metres and a few degrees over ~40 s.
	Drift += DeltaSeconds;
	const float T = Drift * (2.f * PI / 40.f);
	const FVector Right = CameraStartRot.RotateVector(FVector::RightVector);
	MenuCamera->SetActorLocation(CameraStart + Right * (FMath::Sin(T) * 220.f) + FVector(0.f, 0.f, FMath::Sin(T * 0.5f) * 40.f));
	MenuCamera->SetActorRotation(CameraStartRot + FRotator(0.f, FMath::Sin(T) * -4.f, 0.f));
}
