// GDD §10.7: ghost routes of the moves out of the DZ queued during pre-deployment. Cosmetic, client only: the
// queued moves replicate to their own player through the player controller (FDeployMove).

#include "SquadHUD.h"
#include "SquadHUDDraw.h"
#include "SquadPlayerController.h"
#include "Soldier.h"
#include "GridManager.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

using namespace SquadHUDDraw;

void ASquadHUD::DrawDeployMoves(ASquadPlayerController& PC)
{
	const AGridManager* Grid = AGridManager::Find(this);
	if (!Grid || PC.IsTacticalMapOpen() || PC.GetDeployMoves().IsEmpty())
	{
		return;
	}
	const float S = FMath::Clamp(Canvas->ClipY / 1080.f, 0.9f, 1.5f);
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	// Pale and still (no flowing dashes, no blinking square): planned, not happening yet.
	const FLinearColor GhostColor(0.85f, 0.9f, 1.f, 1.f);
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	TArray<FVector2D> Screen;

	for (const FDeployMove& Move : PC.GetDeployMoves())
	{
		const ASoldier* Soldier = Move.Soldier.Get();
		if (!Soldier || Soldier->IsDead())
		{
			continue;
		}
		const float Alpha = Soldier->IsSelected() ? 0.8f : 0.45f;
		const float Thickness = (Soldier->IsSelected() ? 2.f : 1.5f) * S;
		const FLinearColor Color = WithAlpha(GhostColor, Alpha);

		// Soldier -> planned path -> destination, just above the ground; skip it if any point is behind the camera.
		Screen.Reset();
		bool bOnScreen = true;
		auto AddPoint = [&](const FVector& World)
		{
			const FVector P3 = Canvas->Project(World + FVector(0.f, 0.f, 3.f), true);
			bOnScreen &= P3.Z > 0.f;
			Screen.Add(FVector2D(P3.X, P3.Y));
		};
		const FVector Here = Soldier->GetActorLocation();
		AddPoint(FVector(Here.X, Here.Y, Grid->CellToWorld(Soldier->GetCurrentCell()).Z));
		for (const FIntPoint& Cell : Move.Path)
		{
			AddPoint(Grid->CellToWorld(Cell));
		}
		if (Move.Path.IsEmpty() || Move.Path.Last() != Move.Cell)
		{
			AddPoint(Grid->CellToWorld(Move.Cell));
		}
		if (!bOnScreen || Screen.Num() < 2)
		{
			continue;
		}

		// Short dashes with long gaps, continuous round the corners.
		const float Dash = 5.f * S, GapLen = 9.f * S, Period = Dash + GapLen;
		float Travelled = 0.f;
		for (int32 I = 0; I + 1 < Screen.Num(); ++I)
		{
			const FVector2D A = Screen[I], B = Screen[I + 1];
			const float Length = FVector2D::Distance(A, B);
			if (Length < KINDA_SMALL_NUMBER)
			{
				continue;
			}
			const FVector2D Dir = (B - A) / Length;
			const float Phase = FMath::Fmod(Travelled, Period);
			for (float D = -Phase; D < Length; D += Period)
			{
				const float From = FMath::Max(0.f, D), To = FMath::Min(Length, D + Dash);
				if (To > From)
				{
					DrawLine(A.X + Dir.X * From, A.Y + Dir.Y * From, A.X + Dir.X * To, A.Y + Dir.Y * To, Color, Thickness);
				}
			}
			Travelled += Length;
		}

		// Destination: an outlined ground square with the soldier's number, gently pulsing.
		const FVector Centre = Grid->CellToWorld(Move.Cell) + FVector(0.f, 0.f, 3.f);
		const float Half = 40.f * (0.9f + 0.1f * FMath::Sin(Time * 3.f));
		FVector2D Corners[4];
		bool bCornersOnScreen = true;
		const FVector Offsets[4] = { FVector(-Half, -Half, 0.f), FVector(Half, -Half, 0.f), FVector(Half, Half, 0.f), FVector(-Half, Half, 0.f) };
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector P3 = Canvas->Project(Centre + Offsets[I], true);
			bCornersOnScreen &= P3.Z > 0.f;
			Corners[I] = FVector2D(P3.X, P3.Y);
		}
		if (bCornersOnScreen)
		{
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector2D& A = Corners[I];
				const FVector2D& B = Corners[(I + 1) % 4];
				DrawLine(A.X, A.Y, B.X, B.Y, Color, Thickness);
			}
		}
		const FVector2D Tip = Screen.Last();
		DrawText(FString::Printf(TEXT("%d"), Soldier->GetSquadNumber()), WithAlpha(GhostColor, FMath::Min(1.f, Alpha + 0.2f)),
			Tip.X + 6.f * S, Tip.Y - 18.f * S, Font, 1.1f * S);
	}
}
