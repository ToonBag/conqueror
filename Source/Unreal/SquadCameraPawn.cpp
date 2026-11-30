#include "SquadCameraPawn.h"

#include "SquadSettingsPanel.h" // SquadSettings::GetCameraSpeed

#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"

ASquadCameraPawn::ASquadCameraPawn()
{
	PrimaryActorTick.bCanEverTick = false;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->TargetArmLength = ReferenceArmLength;
	SpringArm->SetRelativeRotation(FRotator(CameraPitch, 0.f, 0.f));
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 10.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(FieldOfView);
}

void ASquadCameraPawn::Pan(const FVector2D& Input, float DeltaSeconds)
{
	if (Input.IsNearlyZero())
	{
		return;
	}
	const FRotator Yaw(0.f, GetActorRotation().Yaw, 0.f);
	const FVector Forward = Yaw.RotateVector(FVector::ForwardVector);
	const FVector Right = Yaw.RotateVector(FVector::RightVector);
	const float ZoomFactor = SpringArm->TargetArmLength / ReferenceArmLength;
	AddActorWorldOffset((Forward * Input.X + Right * Input.Y).GetClampedToMaxSize(1.f) * PanSpeed * SquadSettings::GetCameraSpeed() * ZoomFactor * DeltaSeconds);
}

void ASquadCameraPawn::Rotate(float Input, float DeltaSeconds)
{
	if (!FMath::IsNearlyZero(Input))
	{
		AddActorWorldRotation(FRotator(0.f, Input * RotateSpeed * SquadSettings::GetCameraSpeed() * DeltaSeconds, 0.f));
	}
}

void ASquadCameraPawn::DragPan(const FVector2D& PixelDelta, const FVector2D& ViewportSize)
{
	if (PixelDelta.IsNearlyZero() || ViewportSize.X <= 1.f)
	{
		return;
	}
	// Grab the ground: the point under the cursor stays under it. Ground covered by one pixel at the focus point
	// (the arm's end); a pixel up or down the screen covers more ground because the camera looks down at an angle.
	const float PerPixel = 2.f * SpringArm->TargetArmLength * FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5f)) / ViewportSize.X;
	const float PerPixelDepth = PerPixel / FMath::Max(FMath::Sin(FMath::DegreesToRadians(-CameraPitch)), 0.1f);
	const FRotator Yaw(0.f, GetActorRotation().Yaw, 0.f);
	const FVector Forward = Yaw.RotateVector(FVector::ForwardVector);
	const FVector Right = Yaw.RotateVector(FVector::RightVector);
	// Mouse right: the ground follows it, so the camera goes left. Mouse down: the ground comes nearer, camera goes forward.
	AddActorWorldOffset(-Right * PixelDelta.X * PerPixel + Forward * PixelDelta.Y * PerPixelDepth);
}

void ASquadCameraPawn::DragRotate(float PixelDeltaX)
{
	if (!FMath::IsNearlyZero(PixelDeltaX))
	{
		AddActorWorldRotation(FRotator(0.f, PixelDeltaX * DragRotateDegreesPerPixel, 0.f));
	}
}

void ASquadCameraPawn::Zoom(float WheelDelta)
{
	if (!FMath::IsNearlyZero(WheelDelta))
	{
		SpringArm->TargetArmLength = FMath::Clamp(SpringArm->TargetArmLength - WheelDelta * ZoomStep, MinZoom, MaxZoom);
	}
}
