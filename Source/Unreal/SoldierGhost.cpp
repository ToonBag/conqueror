#include "SoldierGhost.h"

#include "Soldier.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadGhost, Log, All);

namespace
{
	// Custom primitive data slots read by M_EnemyGhost (Scripts/Materials/build_ghost_material.py).
	constexpr int32 OpacitySlot = 0;
	constexpr int32 ColorSlot = 1;

	void ApplyGhostLook(UPrimitiveComponent& Piece, UMaterialInterface* Material, const FLinearColor& Color)
	{
		if (Material)
		{
			for (int32 Index = 0; Index < Piece.GetNumMaterials(); ++Index)
			{
				Piece.SetMaterial(Index, Material);
			}
		}
		Piece.SetCustomPrimitiveDataVector3(ColorSlot, FVector(Color.R, Color.G, Color.B));
		Piece.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece.SetCastShadow(false);
		Piece.SetReceivesDecals(false);
		Piece.SetGenerateOverlapEvents(false);
	}
}

ASoldierGhost::ASoldierGhost()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASoldierGhost::AddPiece(UPrimitiveComponent* Piece)
{
	Piece->SetupAttachment(RootComponent);
	Piece->RegisterComponent();
	Pieces.Add(Piece);
}

bool ASoldierGhost::CopyFrom(const ASoldier& Source, UMaterialInterface* Material, const FLinearColor& Color, float Opacity, float HoldTime, float FadeTime)
{
	Hold = FMath::Max(0.f, HoldTime);
	Fade = FMath::Max(0.f, FadeTime);
	StartOpacity = FMath::Clamp(Opacity, 0.f, 1.f);
	SetActorTransform(Source.GetActorTransform());

	// The uniformed model, frozen in its current pose.
	USkeletalMeshComponent* Model = Source.Model; // Non-const: CopyPoseFromSkeletalComponent takes a mutable pointer (only reads it).
	if (Model && Model->IsVisible() && Model->GetSkeletalMeshAsset())
	{
		UPoseableMeshComponent* Pose = NewObject<UPoseableMeshComponent>(this, TEXT("GhostModel"));
		Pose->SetSkinnedAssetAndUpdate(Model->GetSkeletalMeshAsset());
		AddPiece(Pose);
		Pose->SetWorldTransform(Model->GetComponentTransform());
		Pose->CopyPoseFromSkeletalComponent(Model);
		ApplyGhostLook(*Pose, Material, Color);
	}

	// Rifle, grenade in hand, and the bean parts when there is no model: static copies where they are now.
	const UStaticMeshComponent* Statics[] = { Source.WeaponModel, Source.GrenadeModel, Source.BeanBody, Source.BeanTop, Source.BeanBottom, Source.Visor };
	for (const UStaticMeshComponent* From : Statics)
	{
		if (!From || !From->IsVisible() || !From->GetStaticMesh())
		{
			continue;
		}
		UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(this);
		Copy->SetStaticMesh(From->GetStaticMesh());
		AddPiece(Copy);
		Copy->SetWorldTransform(From->GetComponentTransform());
		ApplyGhostLook(*Copy, Material, Color);
	}

	SetOpacity(StartOpacity);
	UE_LOG(LogSquadGhost, Log, TEXT("Ghost of %s at %s: %d pieces, hold %.2fs, fade %.2fs"),
		*Source.GetName(), *GetActorLocation().ToCompactString(), Pieces.Num(), Hold, Fade);
	return Pieces.Num() > 0;
}

void ASoldierGhost::SetOpacity(float Value)
{
	CurrentOpacity = Value;
	for (UPrimitiveComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->SetCustomPrimitiveDataFloat(OpacitySlot, Value);
		}
	}
}

void ASoldierGhost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Hold + Fade)
	{
		UE_LOG(LogSquadGhost, Log, TEXT("Ghost %s faded out after %.2fs"), *GetName(), Age);
		Destroy();
		return;
	}
	const float Alpha = Age <= Hold || Fade <= 0.f ? 1.f : 1.f - (Age - Hold) / Fade;
	SetOpacity(StartOpacity * Alpha);
}
