// Battlefield overlays for the player's own soldiers: move range, cover-direction preview and cover vision cones.
// Canvas drawing projected onto the ground, like the plan marks (SquadHUDTacticalMap.cpp). Cosmetic, client only.

#include "SquadHUD.h"
#include "SquadHUDDraw.h"
#include "SquadUIStyle.h"
#include "SquadPlayerController.h"
#include "Soldier.h"
#include "SoldierData.h"
#include "GridManager.h"
#include "CoverData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "HAL/IConsoleManager.h"

using namespace SquadHUDDraw;

namespace Overlays
{
	// Move range outline (GDD §4.3): faint, so it reads as a boundary rather than a marking.
	const FLinearColor RangeColor(0.85f, 0.9f, 1.f, 0.22f);
	constexpr float RangeLineWidth = 1.6f;
	constexpr float RangeRefreshInterval = 0.2f;
	constexpr int32 RangeCircleSegments = 160;

	// Grenade range (GDD §7, §13): faint amber dashes, a little stronger while Alt aims a throw.
	const FLinearColor GrenadeRangeColor(1.f, 0.62f, 0.18f, 0.4f);
	const FLinearColor GrenadeRangeAimColor(1.f, 0.62f, 0.18f, 0.75f);
	constexpr float GrenadeRangeLineWidth = 2.4f;
	constexpr int32 GrenadeRangeSegments = 72;

	TAutoConsoleVariable<bool> CVarGrenadeRangeRing(
		TEXT("squad.GrenadeRangeRing"), true,
		TEXT("Draw the faint grenade throw range ring round the selected soldiers (GDD §7, §13)."));

	// Cover preview (GDD §9.2): ring sectors round the hovered cell, one per adjacent piece of cover.
	const FLinearColor CoverLeanColor(0.45f, 0.95f, 0.5f, 1.f);
	const FLinearColor CoverBackColor(1.f, 0.78f, 0.3f, 1.f);
	constexpr float CoverInnerMetres = 0.55f;
	constexpr float CoverOuterMetres = 2.6f;
	constexpr int32 CoverArcSegments = 12;

	// Vision cone (GDD §9.3).
	const FLinearColor VisionColor(0.8f, 0.92f, 1.f, 1.f);
	constexpr float VisionFillAlpha = 0.11f;
	constexpr float VisionEdgeAlpha = 0.4f;
	constexpr int32 VisionRays = 49;
	constexpr float VisionRayStepMetres = 0.5f;
	constexpr float VisionFadeIn = 0.2f;
	constexpr float VisionFadeOut = 0.9f;
	/** The soldier's facing must hold within this many degrees for VisionSettleTime before the cone flashes. */
	constexpr float VisionSettleTolerance = 0.5f;
	constexpr float VisionSettleTime = 0.12f;

	TAutoConsoleVariable<FString> CVarDebugHoverCell(
		TEXT("squad.DebugHoverCell"), TEXT(""),
		TEXT("\"X Y\": draw the cover preview as if the cursor were on that cell (tests). Empty: use the cursor."),
		ECVF_Cheat);

	FVector2D YawDir(float YawDeg)
	{
		const float R = FMath::DegreesToRadians(YawDeg);
		return FVector2D(FMath::Cos(R), FMath::Sin(R));
	}

	float SideYaw(FIntPoint Side)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Side.Y), static_cast<float>(Side.X)));
	}
}

void ASquadHUD::DrawBattlefieldOverlays(ASquadPlayerController& PC)
{
	if (!Canvas || !Canvas->DefaultTexture || !AGridManager::Find(this))
	{
		return;
	}
	UpdateVisionFlashes(PC);

	TArray<FCanvasUVTri> Tris;
	TArray<TPair<FString, FVector2D>> Labels;
	TArray<FLinearColor> LabelColors;
	AddVisionFlashes(PC, Tris);
	AddMoveRange(PC, Tris);
	AddGrenadeRange(PC, Tris);
	AddCoverPreview(PC, Tris, Labels, LabelColors);

	if (Tris.Num() > 0)
	{
		FCanvasTriangleItem Item(Tris, Canvas->DefaultTexture->GetResource());
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	const float S = LastScale;
	for (int32 I = 0; I < Labels.Num(); ++I)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Labels[I].Key, TW, TH, Font, 0.85f * S);
		const FVector2D At = Labels[I].Value - FVector2D(TW * 0.5f, TH * 0.5f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), At.X - 3.f * S, At.Y - 1.f * S, TW + 6.f * S, TH + 2.f * S);
		DrawText(Labels[I].Key, LabelColors[I], At.X, At.Y, Font, 0.85f * S);
	}
}

// ------------------------------------------------------------------------------------------------ Move range

void ASquadHUD::AddMoveRange(ASquadPlayerController& PC, TArray<FCanvasUVTri>& Tris)
{
	using namespace Overlays;

	AGridManager* Grid = AGridManager::Find(this);
	const TArray<ASoldier*> Selected = PC.GetSelectedSoldiers();
	if (!Grid || Selected.Num() == 0)
	{
		MoveRangeEdges.Reset();
		return;
	}

	const float Now = GetWorld()->GetRealTimeSeconds();
	if (MoveRangeRefreshTime < 0.f || Now - MoveRangeRefreshTime >= RangeRefreshInterval)
	{
		MoveRangeRefreshTime = Now;
		MoveRangeEdges.Reset();

		// Mirror ASquadPlayerController::IssueMove: one soldier goes where it's sent; a group keeps its formation
		// round the lowest-numbered selected soldier, and only the soldiers able to act move.
		TArray<ASoldier*> Movers;
		for (ASoldier* Soldier : Selected)
		{
			if (Soldier && !Soldier->IsDead() && (Selected.Num() == 1 || Soldier->CanAct()))
			{
				Movers.Add(Soldier);
			}
		}
		// Nothing limits the move when every living squad-mate goes with it (dragged soldiers follow their dragger).
		bool bLimited = false;
		for (const TWeakObjectPtr<ASoldier>& Weak : Grid->GetSoldiers())
		{
			const ASoldier* Mate = Weak.Get();
			if (Movers.Num() > 0 && Mate && !Mate->IsDead() && Mate->Team == Movers[0]->Team && !Movers.Contains(Mate)
				&& !Movers.Contains(Mate->GetDraggedBy()))
			{
				bLimited = true;
				break;
			}
		}
		if (bLimited && Movers.Num() > 0 && Movers[0]->GetSoldierData()->SquadCohesionLimit > 0.f)
		{
			// GDD §4.3 (as ASoldier::IsCohesiveDestination judges it): each mover must end up within the limit of every
			// squad-mate staying behind, or no further from it than it already is. For the lead soldier's cell that is a
			// circle per (mover, mate) pair, centred on the mate shifted by the mover's place in the formation. The
			// range is where all the circles overlap, so its outline is the parts of each circle inside all the others.
			const float Limit = Movers[0]->GetSoldierData()->SquadCohesionLimit;
			const FIntPoint Anchor = Selected[0]->GetDestinationCell();
			struct FCircle { FVector2D Centre; float Radius; };
			TArray<FCircle> Circles; // In cells.
			for (const ASoldier* Mover : Movers)
			{
				const FIntPoint Offset = Selected.Num() == 1 ? FIntPoint::ZeroValue : Mover->GetDestinationCell() - Anchor;
				const FVector2D Here(Mover->GetCohesionCell());
				for (const TWeakObjectPtr<ASoldier>& Weak : Grid->GetSoldiers())
				{
					const ASoldier* Mate = Weak.Get();
					if (!Mate || Mate->IsDead() || !Mover->IsSquadMate(Mate) || Movers.Contains(Mate) || Movers.Contains(Mate->GetDraggedBy()))
					{
						continue;
					}
					const FVector2D MateCell(Mate->GetCohesionCell());
					Circles.Add({ MateCell - FVector2D(Offset), FMath::Max(Limit, static_cast<float>(FVector2D::Distance(Here, MateCell))) });
				}
			}

			const FVector2D Cell0(Grid->CellToWorld(FIntPoint::ZeroValue));
			const float Size = Grid->CellSize;
			const FBox2D MapBox(Cell0 - FVector2D(Size * 0.5f), Cell0 + FVector2D(Grid->GridSizeX - 0.5f, Grid->GridSizeY - 0.5f) * Size);
			auto ToWorld = [&](const FVector2D& C) { return Cell0 + C * Size; };
			for (int32 I = 0; I < Circles.Num(); ++I)
			{
				const FCircle& C = Circles[I];
				for (int32 K = 0; K < RangeCircleSegments; ++K)
				{
					const float A0 = 2.f * PI * K / RangeCircleSegments, A1 = 2.f * PI * (K + 1) / RangeCircleSegments;
					const FVector2D P0 = C.Centre + C.Radius * FVector2D(FMath::Cos(A0), FMath::Sin(A0));
					const FVector2D P1 = C.Centre + C.Radius * FVector2D(FMath::Cos(A1), FMath::Sin(A1));
					const FVector2D Mid = (P0 + P1) * 0.5f;
					bool bInside = MapBox.IsInside(ToWorld(Mid)); // The map's own edge isn't drawn.
					for (int32 J = 0; J < Circles.Num() && bInside; ++J)
					{
						bInside = J == I || FVector2D::Distance(Mid, Circles[J].Centre) <= Circles[J].Radius + 0.01f;
					}
					if (bInside)
					{
						MoveRangeEdges.Emplace(ToWorld(P0), ToWorld(P1));
					}
				}
			}
		}
	}

	const float W = FMath::Max(1.f, RangeLineWidth * LastScale);
	for (const TPair<FVector2D, FVector2D>& E : MoveRangeEdges)
	{
		FVector2D A, B;
		if (ProjectGround(PC, E.Key, A) && ProjectGround(PC, E.Value, B))
		{
			AddSegment(Tris, A, B, W, RangeColor);
		}
	}
}

// ------------------------------------------------------------------------------------------------ Grenade range

void ASquadHUD::AddGrenadeRange(ASquadPlayerController& PC, TArray<FCanvasUVTri>& Tris)
{
	using namespace Overlays;

	// GDD §7, §13: a faint dashed ring at the maximum throw range, measured (like the throw) from the centre of the
	// square the soldier stands on. Only the player's selected soldiers that could throw; stronger while Alt aims.
	AGridManager* Grid = AGridManager::Find(this);
	if (!Grid || !CVarGrenadeRangeRing.GetValueOnGameThread())
	{
		return;
	}
	const bool bAiming = PC.IsAimingGrenade();
	const FLinearColor Color = bAiming ? GrenadeRangeAimColor : GrenadeRangeColor;
	const float W = FMath::Max(1.f, GrenadeRangeLineWidth * LastScale);
	for (const ASoldier* Soldier : PC.GetSelectedSoldiers())
	{
		if (!Soldier || Soldier->IsDead() || Soldier->IsDowned() || Soldier->GetGrenades() <= 0 || Soldier->Team != PC.PlayerTeam)
		{
			continue;
		}
		const FVector2D Centre(Grid->CellToWorld(Soldier->GetCurrentCell()));
		const float Radius = Soldier->GetSoldierData()->GrenadeMaxThrowRange * Grid->CellSize;
		for (int32 K = 0; K < GrenadeRangeSegments; K += 2) // Every other segment: dashed, unlike the move range.
		{
			const float A0 = 2.f * PI * K / GrenadeRangeSegments, A1 = 2.f * PI * (K + 1) / GrenadeRangeSegments;
			FVector2D A, B;
			if (ProjectGround(PC, Centre + Radius * FVector2D(FMath::Cos(A0), FMath::Sin(A0)), A)
				&& ProjectGround(PC, Centre + Radius * FVector2D(FMath::Cos(A1), FMath::Sin(A1)), B))
			{
				AddSegment(Tris, A, B, W, Color);
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------ Cover preview

void ASquadHUD::AddCoverPreview(ASquadPlayerController& PC, TArray<FCanvasUVTri>& Tris, TArray<TPair<FString, FVector2D>>& Labels, TArray<FLinearColor>& LabelColors)
{
	using namespace Overlays;

	AGridManager* Grid = AGridManager::Find(this);
	ASoldier* Soldier = PC.GetSelectedSoldier();
	FIntPoint Cell = FIntPoint::ZeroValue;
	bool bHover = Grid && Grid->GetHoveredCell(Cell);
	const FString DebugCell = CVarDebugHoverCell.GetValueOnGameThread();
	FString XStr, YStr;
	if (Grid && DebugCell.TrimStartAndEnd().Split(TEXT(" "), &XStr, &YStr))
	{
		Cell = FIntPoint(FCString::Atoi(*XStr), FCString::Atoi(*YStr));
		bHover = Grid->IsInBounds(Cell);
	}
	if (!Grid || !Soldier || !Soldier->CanAct() || !bHover)
	{
		return;
	}
	// Plain hover only: Shift (face / attack) and Alt (grenade) clicks don't move the soldier there.
	if (PC.IsInputKeyDown(EKeys::LeftShift) || PC.IsInputKeyDown(EKeys::RightShift)
		|| PC.IsInputKeyDown(EKeys::LeftAlt) || PC.IsInputKeyDown(EKeys::RightAlt))
	{
		return;
	}

	const FIntPoint Sides[4] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
	bool bAnyCover = false;
	for (const FIntPoint& Side : Sides)
	{
		bAnyCover |= Grid->IsCoverPiece(Cell, Side); // Not the middle of a full wall's face.
	}
	if (!bAnyCover)
	{
		return;
	}

	// Which way the soldier will face on arrival: the direction of its last step (it then leans on the cover
	// nearest that, GDD §9.2). Already standing there: the way it faces now.
	const FIntPoint From = Soldier->GetCurrentCell();
	if (CoverPreviewSoldier.Get() != Soldier || CoverPreviewFrom != From || CoverPreviewCell != Cell
		|| CoverPreviewRevision != Grid->GetCoverRevision())
	{
		CoverPreviewRevision = Grid->GetCoverRevision(); // A breached wall (GDD §9.4) can open new paths.
		CoverPreviewSoldier = Soldier;
		CoverPreviewFrom = From;
		CoverPreviewCell = Cell;
		bCoverPreviewReachable = false;
		if (Cell == From)
		{
			bCoverPreviewReachable = true;
			CoverPreviewArrivalYaw = Soldier->GetActorRotation().Yaw;
		}
		else if (Grid->IsCellFreeAsDestination(Cell, Soldier) && Soldier->IsCohesiveDestination(Cell))
		{
			TArray<FIntPoint> Path;
			if (Grid->FindPath(From, Cell, Soldier, Path) && Path.Num() > 0)
			{
				const FIntPoint Prev = Path.Num() >= 2 ? Path[Path.Num() - 2] : From;
				CoverPreviewArrivalYaw = SideYaw(Cell - Prev);
				bCoverPreviewReachable = true;
			}
		}
	}
	if (!bCoverPreviewReachable)
	{
		return;
	}
	const float ArrivalYaw = Cell == From ? Soldier->GetActorRotation().Yaw : CoverPreviewArrivalYaw;
	FIntPoint LeanSide = FIntPoint::ZeroValue;
	const bool bLeans = Grid->FindCoverToLeanOn(Cell, ArrivalYaw, LeanSide);

	const UCoverData* Data = Grid->GetCoverData();
	const FVector2D Centre(Grid->CellToWorld(Cell));
	const float Metre = Grid->CellSize;
	const float Half = Data->CoverArcHalfAngle;
	const float Pulse = 0.85f + 0.15f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f);
	const float S = LastScale;

	for (const FIntPoint& Side : Sides)
	{
		const FGridCoverCell* Cover = Grid->GetCoverCell(Cell + Side);
		if (!Cover || !Grid->IsCoverPiece(Cell, Side))
		{
			continue;
		}
		const bool bLean = bLeans && Side == LeanSide;
		const FLinearColor Base = bLean ? CoverLeanColor : CoverBackColor;
		const float FillA = bLean ? 0.3f * Pulse : 0.12f;
		const float EdgeA = bLean ? 0.85f : 0.35f;
		const float Yaw = SideYaw(Side);

		// Ring sector from the inner to the outer radius across the cover's arc (GDD §9.2: fire from within it is covered).
		TArray<FVector2D> Inner, Outer;
		bool bOk = true;
		for (int32 I = 0; I <= CoverArcSegments && bOk; ++I)
		{
			const FVector2D Dir = YawDir(Yaw - Half + 2.f * Half * I / CoverArcSegments);
			FVector2D PI0, PO0;
			bOk = ProjectGround(PC, Centre + Dir * CoverInnerMetres * Metre, PI0) && ProjectGround(PC, Centre + Dir * CoverOuterMetres * Metre, PO0);
			Inner.Add(PI0);
			Outer.Add(PO0);
		}
		if (!bOk)
		{
			continue;
		}
		const FLinearColor Fill = WithAlpha(Base, FillA);
		const FLinearColor Edge = WithAlpha(Base, EdgeA);
		const float W = FMath::Max(1.f, (bLean ? 2.f : 1.2f) * S);
		for (int32 I = 0; I < CoverArcSegments; ++I)
		{
			AddTri(Tris, Inner[I], Outer[I], Outer[I + 1], Fill);
			AddTri(Tris, Inner[I], Outer[I + 1], Inner[I + 1], Fill);
			AddSegment(Tris, Outer[I], Outer[I + 1], W, Edge, false);
		}
		AddSegment(Tris, Inner[0], Outer[0], W, Edge, false);
		AddSegment(Tris, Inner.Last(), Outer.Last(), W, Edge, false);

		// "-50 LOW WALL" on the leaned-on cover; the reduced value (back turned) on the rest.
		const float Reduction = Data->GetReduction(Cover->Type) * (bLean ? 1.f : Data->NotLeaningCoverMultiplier);
		FVector2D LabelAt;
		if (ProjectGround(PC, Centre + YawDir(Yaw) * (CoverOuterMetres + 0.45f) * Metre, LabelAt))
		{
			Labels.Emplace(FString::Printf(TEXT("-%.0f %s%s"), Reduction, UCoverData::GetCoverName(Cover->Type), bLean ? TEXT("") : TEXT(" (BACK)")), LabelAt);
			LabelColors.Add(WithAlpha(Base, bLean ? 0.95f : 0.6f));
		}
	}
}

// ------------------------------------------------------------------------------------------------ Vision cones

namespace
{
	TAutoConsoleVariable<int32> CVarVisionFlashDebug(TEXT("squad.VisionFlashDebug"), 0,
		TEXT("Debug: 1 keeps each soldier's vision-cone flash on screen (until it moves) and draws it stronger, to check its shape."));
}

void ASquadHUD::UpdateVisionFlashes(ASquadPlayerController& PC)
{
	using namespace Overlays;

	AGridManager* Grid = AGridManager::Find(this);
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bHold = CVarVisionFlashDebug.GetValueOnGameThread() != 0;
	VisionFlashes.RemoveAll([&](const FVisionFlash& F)
	{
		return !F.Soldier.IsValid() || F.Soldier->IsDead() || (bHold ? F.Soldier->IsMoving() : Now - F.StartTime > VisionFlashDuration);
	});
	if (!Grid)
	{
		return;
	}

	const UCoverData* Data = Grid->GetCoverData();
	const float MaxSight = Data->MaxSightRange > 0.f ? Data->MaxSightRange : 40.f;
	const float TargetHeight = Data->GetSightHeight(ESoldierStance::Standing);

	for (const TWeakObjectPtr<ASoldier>& Weak : Grid->GetSoldiers())
	{
		ASoldier* Soldier = Weak.Get();
		if (!Soldier || Soldier->Team != PC.PlayerTeam || Soldier->IsDead())
		{
			continue;
		}
		// Only once the soldier has finished turning into the lean: arriving at cover it is still facing the way it
		// ran for a moment (already within the leaning angle), and the cone must show where it ends up looking.
		const float Yaw = Soldier->GetActorRotation().Yaw;
		FFacingSettle& Settle = VisionFacing.FindOrAdd(Soldier);
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Settle.Yaw, Yaw)) > VisionSettleTolerance)
		{
			Settle.Since = Now;
		}
		Settle.Yaw = Yaw;
		if (Soldier->IsMoving())
		{
			VisionFlashCells.Remove(Soldier); // Off to new cover: flash again when it settles in.
			continue;
		}
		const FIntPoint Cell = Soldier->GetCurrentCell();
		const FIntPoint* Flashed = VisionFlashCells.Find(Soldier);
		if (!Soldier->IsLeaningOnCover() || (Flashed && *Flashed == Cell) || Now - Settle.Since < VisionSettleTime)
		{
			continue; // Turning away from the cover and back doesn't flash it again.
		}
		FIntPoint LeanSide;
		if (!Grid->FindCoverToLeanOn(Cell, Yaw, LeanSide) || !Grid->IsCoverPiece(Cell, LeanSide))
		{
			continue; // Up against the middle of a full wall: it blocks sight but isn't a cover piece.
		}
		VisionFlashCells.Add(Soldier, Cell);

		// One cone of everything the soldier sees (GDD §9.3), fanned out from where it stands: its facing ±60°, widened
		// to take in what it sees by leaning out past a wall's edge (§9.2) from the open cell beside the wall's end -
		// everything beyond the wall's row, or looking down a wall's face, outwards from it.
		float From = -VisionFlashHalfAngle;
		float To = VisionFlashHalfAngle;
		TArray<FWallPeek> Peeks;
		Grid->GetWallPeeks(Cell, Yaw, Peeks);
		for (const FWallPeek& Peek : Peeks)
		{
			const float TowardYaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Peek.Toward.Y), static_cast<float>(Peek.Toward.X)));
			const float Rel = FMath::FindDeltaAngleDegrees(Yaw, TowardYaw); // Within the leaning angle, so |Rel| < 90.
			const bool bEdgeIsPositive = Peek.Edge == FIntPoint(-Peek.Toward.Y, Peek.Toward.X); // +90° yaw from Toward.
			const float Lo = !Peek.bAlongWall ? Rel - 90.f : (bEdgeIsPositive ? Rel : Rel - 90.f);
			const float Hi = !Peek.bAlongWall ? Rel + 90.f : (bEdgeIsPositive ? Rel + 90.f : Rel);
			From = FMath::Min(From, Lo);
			To = FMath::Max(To, Hi);
		}
		// Right behind a window it looks out over a wide arc (§9.3): widen the cone to the window's view.
		TArray<FWindowView, TInlineAllocator<4>> Windows;
		Grid->GetWindowViews(Cell, Soldier->GetSightHeight(), Windows);
		for (const FWindowView& Window : Windows)
		{
			const float TowardYaw = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Window.Toward.Y), static_cast<float>(Window.Toward.X)));
			const float Rel = FMath::FindDeltaAngleDegrees(Yaw, TowardYaw);
			if (FMath::Abs(Rel) < 90.f) // Only the window it faces.
			{
				From = FMath::Min(From, Rel - Data->WindowViewHalfAngle);
				To = FMath::Max(To, Rel + Data->WindowViewHalfAngle);
			}
		}
		const FVector2D Apex = FVector2D(Grid->CellToWorld(Cell) + Soldier->GetCoverHugOffset());
		AddVisionFan(*Grid, *Soldier, Apex, Yaw + From, FMath::Min(To - From, 359.f), 0.3f, Soldier->GetLookOutHeight(), TargetHeight, MaxSight, Now);
	}
}

void ASquadHUD::AddVisionFan(const AGridManager& Grid, const ASoldier& Soldier, const FVector2D& Apex, float FirstYaw, float SpanYaw,
	float MinReach, float Height, float TargetHeight, float MaxSight, float Now)
{
	using namespace Overlays;

	FVisionFlash& Flash = VisionFlashes.AddDefaulted_GetRef();
	Flash.Soldier = const_cast<ASoldier*>(&Soldier);
	Flash.StartTime = Now;
	Flash.Apex = Apex;
	FIntPoint ApexCell;
	Grid.WorldToCell(FVector(Apex, Grid.GetActorLocation().Z), ApexCell);
	// About one ray every 2.5° (49 over the normal 120° cone), so a wide cone keeps the same detail.
	const int32 Rays = FMath::Max(VisionRays, FMath::CeilToInt(SpanYaw / 2.5f) + 1);
	TArray<FIntPoint, TInlineAllocator<3>> Origins;
	for (int32 R = 0; R < Rays; ++R)
	{
		const FVector2D Dir = YawDir(FirstYaw + SpanYaw * R / (Rays - 1));
		float Reach = 0.f;
		FIntPoint LastCell = ApexCell;
		bool bLastVisible = true;
		for (float D = VisionRayStepMetres; D <= MaxSight + KINDA_SMALL_NUMBER; D += VisionRayStepMetres)
		{
			FIntPoint Probe;
			if (!Grid.WorldToCell(FVector(Apex + Dir * D * Grid.CellSize, Grid.GetActorLocation().Z), Probe))
			{
				break; // Off the map.
			}
			if (Probe != LastCell)
			{
				LastCell = Probe;
				// Cover cells aren't judged; the ground beyond them is. A ray carries on past a wall only while what lies
				// beyond is still seen (from the open cell the soldier leans out from), so the cone stays one shape.
				// Rubble (GDD §9.4) can be stood on, so it is judged like open ground.
				if (const FGridCoverCell* Cover = Grid.GetCoverCell(Probe); Cover && !Cover->bPassable)
				{
					continue;
				}
				Soldier.GetSightOrigins(Probe, Origins);
				bLastVisible = false;
				for (const FIntPoint& Origin : Origins)
				{
					if (Grid.HasLineOfSight(Origin, Probe, Height, TargetHeight))
					{
						bLastVisible = true;
						break;
					}
				}
			}
			if (!bLastVisible)
			{
				break;
			}
			if (const FGridCoverCell* Cover = Grid.GetCoverCell(Probe); !Cover || Cover->bPassable)
			{
				Reach = D; // The edge sits on seen ground, never inside a wall.
			}
		}
		Flash.Edge.Add(Apex + Dir * FMath::Max(Reach, MinReach) * Grid.CellSize);
	}
}

void ASquadHUD::AddVisionFlashes(ASquadPlayerController& PC, TArray<FCanvasUVTri>& Tris)
{
	using namespace Overlays;

	const float Now = GetWorld()->GetTimeSeconds();
	const float W = FMath::Max(1.f, 1.5f * LastScale);
	for (const FVisionFlash& Flash : VisionFlashes)
	{
		const float T = Now - Flash.StartTime;
		const bool bHold = CVarVisionFlashDebug.GetValueOnGameThread() != 0;
		const float Envelope = bHold ? 3.f : FMath::Clamp(FMath::Min(T / VisionFadeIn, (VisionFlashDuration - T) / VisionFadeOut), 0.f, 1.f);
		if (Envelope <= 0.f || Flash.Edge.Num() < 2)
		{
			continue;
		}
		FVector2D Apex;
		if (!ProjectGround(PC, Flash.Apex, Apex))
		{
			continue;
		}
		TArray<FVector2D> P;
		P.SetNum(Flash.Edge.Num());
		TBitArray<> Ok(false, Flash.Edge.Num());
		for (int32 I = 0; I < Flash.Edge.Num(); ++I)
		{
			Ok[I] = ProjectGround(PC, Flash.Edge[I], P[I]);
		}
		const FLinearColor Fill = WithAlpha(VisionColor, VisionFillAlpha * Envelope);
		const FLinearColor Edge = WithAlpha(VisionColor, VisionEdgeAlpha * Envelope);
		for (int32 I = 0; I + 1 < P.Num(); ++I)
		{
			if (Ok[I] && Ok[I + 1])
			{
				AddTri(Tris, Apex, P[I], P[I + 1], Fill);
				AddSegment(Tris, P[I], P[I + 1], W, Edge, false);
			}
		}
		if (Ok[0])
		{
			AddSegment(Tris, Apex, P[0], W, Edge, false);
		}
		if (Ok[P.Num() - 1])
		{
			AddSegment(Tris, Apex, P.Last(), W, Edge, false);
		}
	}
}

// ---------------------------------------------------------------- Injury markers (GDD §5.1, §13.4)

void ASquadHUD::DrawInjuryMarkers(ASquadPlayerController& PC)
{
	if (!Canvas || IsRunningDedicatedServer())
	{
		return;
	}
	AGridManager* Grid = AGridManager::Find(this);
	if (!Grid)
	{
		return;
	}
	const float S = LastScale;
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	const float Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;

	for (const TWeakObjectPtr<ASoldier>& Weak : Grid->GetSoldiers())
	{
		const ASoldier* Soldier = Weak.Get();
		// Own and allied soldiers only: the enemy never learns who is waiting for a medic.
		if (!Soldier || Soldier->Team != PC.PlayerTeam || !Soldier->IsInjured())
		{
			continue;
		}
		// Above the (prone) soldier's name and status labels. Projected with the canvas so it lines up at any
		// render size (screenshots, the editor viewport).
		const FVector P3 = Canvas->Project(Soldier->GetActorLocation() + Soldier->GetStackOffset() + FVector(0.f, 0.f, 185.f), true);
		if (P3.Z <= 0.f)
		{
			continue; // Behind the camera.
		}
		const FVector2D P(P3.X, P3.Y);
		const float Bleed = Soldier->GetBleedOutRemaining();
		const bool bPaused = Soldier->IsBleedOutPaused();
		const FString Timer = Bleed > 0.f ? FString::Printf(TEXT("%ds"), FMath::CeilToInt(Bleed)) : FString();
		float TW = 0.f, TH = 0.f;
		GetTextSize(Timer, TW, TH, Font, 1.1f * S);

		const float Icon = 16.f * S;
		const float Pad = 4.f * S;
		const float Gap = Timer.IsEmpty() ? 0.f : 5.f * S;
		const float W = Pad + Icon + Gap + TW + Pad + (Timer.IsEmpty() ? 0.f : 2.f * S);
		const float H = Icon + 2.f * Pad;
		const float X = FMath::RoundToFloat(P.X - W * 0.5f);
		const float Y = FMath::RoundToFloat(P.Y - H);
		DrawGlass(X, Y, W, H, SquadUI::PanelFill);

		// Red cross on white: the medical symbol. Pulses in the last 10 s while nobody is treating the soldier.
		const float IX = X + Pad, IY = Y + Pad;
		DrawRect(FLinearColor(0.96f, 0.96f, 0.94f), IX, IY, Icon, Icon);
		const float Arm = FMath::RoundToFloat(Icon * 0.22f);
		const float Len = FMath::RoundToFloat(Icon * 0.72f);
		const float Off = FMath::RoundToFloat((Icon - Len) * 0.5f);
		const float Mid = FMath::RoundToFloat((Icon - Arm) * 0.5f);
		float CrossAlpha = 1.f;
		if (!bPaused && Bleed > 0.f && Bleed <= 10.f)
		{
			CrossAlpha = 0.55f + 0.45f * (0.5f + 0.5f * FMath::Cos(Now * 2.f * PI * 1.5f));
		}
		const FLinearColor Red(0.84f, 0.08f, 0.08f, CrossAlpha);
		DrawRect(Red, IX + Off, IY + Mid, Len, Arm);
		DrawRect(Red, IX + Mid, IY + Off, Arm, Len);

		if (!Timer.IsEmpty())
		{
			// Green while a medic holds the timer (GDD §5.2), red in the last 10 s, otherwise white.
			const FLinearColor TextColor = bPaused ? SquadUI::Good : (Bleed <= 10.f ? SquadUI::Danger : SquadUI::TextHi);
			DrawText(Timer, TextColor, IX + Icon + Gap, Y + (H - TH) * 0.5f, Font, 1.1f * S);
		}
	}
}

// ------------------------------------------------------------------------------------------------ Rank chevrons

namespace
{
	/** A straight stroke as two triangles, overshooting each end by half its width so joined strokes meet cleanly. */
	void AddStroke(TArray<FCanvasUVTri>& Tris, FVector2D A, FVector2D B, float Thickness, const FLinearColor& Color)
	{
		FVector2D Dir = B - A;
		if (!Dir.Normalize())
		{
			return;
		}
		A -= Dir * Thickness * 0.5f;
		B += Dir * Thickness * 0.5f;
		const FVector2D Side(-Dir.Y * Thickness * 0.5f, Dir.X * Thickness * 0.5f);
		SquadHUDDraw::AddTri(Tris, A + Side, B + Side, B - Side, Color);
		SquadHUDDraw::AddTri(Tris, A + Side, B - Side, A - Side, Color);
	}
}

void ASquadHUD::DrawRankChevrons(const FVector2D& Centre, int32 Count, float HalfWidth, const FLinearColor& Color)
{
	Count = FMath::Clamp(Count, 1, 4);
	// Whole pixels throughout, so the strokes land on the same pixel grid every frame and stay crisp.
	HalfWidth = FMath::RoundToFloat(HalfWidth);
	const float Drop = FMath::RoundToFloat(HalfWidth * 0.625f);   // Arm rise from the tip to its outer end.
	const float Thick = FMath::Max(2.f, FMath::RoundToFloat(HalfWidth * 0.3f));
	const float Outline = Thick + 2.f * FMath::Max(1.f, FMath::RoundToFloat(HalfWidth * 0.16f));
	// Between stacked chevrons: wide enough for a dark line between two white strokes, or a stack blurs into a blob.
	const float Step = FMath::Max(Drop, Thick + 3.f);
	const float Height = Drop + (Count - 1) * Step;
	const float BottomTip = FMath::RoundToFloat(Centre.Y + Height * 0.5f);

	TArray<FCanvasUVTri> Tris;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		// Dark outline under all of them first, so the stack reads on pale ground and on trees alike.
		const FLinearColor C = Pass == 0 ? FLinearColor(0.07f, 0.08f, 0.06f, 0.9f) : Color;
		const float T = Pass == 0 ? Outline : Thick;
		for (int32 I = 0; I < Count; ++I)
		{
			// Point down, stacked upward from the lowest, like the stripes on a sleeve.
			const FVector2D Tip(FMath::RoundToFloat(Centre.X), BottomTip - I * Step);
			AddStroke(Tris, Tip + FVector2D(-HalfWidth, -Drop), Tip, T, C);
			AddStroke(Tris, Tip + FVector2D(HalfWidth, -Drop), Tip, T, C);
		}
	}
	FCanvasTriangleItem Item(Tris, Canvas->DefaultTexture->GetResource());
	Canvas->DrawItem(Item);
}

void ASquadHUD::DrawSquadRanks(ASquadPlayerController& PC)
{
	if (!Canvas || IsRunningDedicatedServer())
	{
		return;
	}
	const float S = LastScale;

	// Own squad only: the numbers are the player's selection keys (GDD §13), meaningless on anyone else's soldiers.
	// (The chevrons on move destinations are meshes on the floor, ASoldier::UpdateMoveMarker.)
	for (const ASoldier* Soldier : PC.GetSquad())
	{
		if (!Soldier || Soldier->IsDead())
		{
			continue;
		}
		// Stacked up from just over the head, about as wide as the head, under the status line (which is lifted for
		// own soldiers to make room, ASoldier::GetRankMarkLift). Selected soldiers' chevrons are gold, like the
		// border of their squad-bar card.
		// The label base sits under the top of the soldier model's helmet as seen from the steep camera: start higher.
		const FVector HeadP = Canvas->Project(Soldier->GetActorLocation() + Soldier->GetStackOffset() + FVector(0.f, 0.f, Soldier->GetLabelBaseHeight() + 25.f), true);
		if (HeadP.Z <= 0.f)
		{
			continue;
		}
		const float HalfWidth = 8.f * S;
		const int32 Count = FMath::Clamp(Soldier->GetSquadNumber(), 1, 4);
		const float StackH = FMath::RoundToFloat(HalfWidth * 0.625f) * Count; // Drop + (Count - 1) * Step, near enough.
		DrawRankChevrons(FVector2D(HeadP.X, HeadP.Y - 4.f * S - StackH * 0.5f), Count, HalfWidth,
			Soldier->IsSelected() ? SquadUI::Accent : SquadUI::TextHi);
	}
}
