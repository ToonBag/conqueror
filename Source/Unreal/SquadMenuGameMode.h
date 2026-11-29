#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "SquadMenuGameMode.generated.h"

class ACameraActor;
class USquadLobbyWidget;

/**
 * Game mode of the main menu map (/Game/Maps/MainMenu, GDD §3.1): no pawn, no match; the player controller shows the
 * lobby hub over a slowly drifting view of the diorama backdrop.
 */
UCLASS()
class UNREAL_API ASquadMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASquadMenuGameMode();
};

/**
 * Main menu controller: mouse-driven UI, the USquadLobbyWidget, the backdrop camera (the CameraActor tagged
 * "MenuCamera", drifting gently around its start) and the lobby sign-in with the saved name.
 */
UCLASS()
class UNREAL_API ASquadMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASquadMenuPlayerController();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<USquadLobbyWidget> LobbyWidget;
	UPROPERTY() TObjectPtr<ACameraActor> MenuCamera;
	FVector CameraStart = FVector::ZeroVector;
	FRotator CameraStartRot = FRotator::ZeroRotator;
	float Drift = 0.f;
};
