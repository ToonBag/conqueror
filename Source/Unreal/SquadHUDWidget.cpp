#include "SquadHUDWidget.h"

#include "LootSystem.h"
#include "MapZoneColors.h"
#include "Soldier.h"
#include "SoldierData.h"
#include "SquadGameState.h"
#include "SquadHUD.h"
#include "SquadHUDPaint.h"
#include "SquadPlayerController.h"
#include "SquadUIStyle.h"
#include "WeaponData.h"
#include "Engine/World.h"

using namespace SquadUI;

namespace
{
	// ---- Squad bar sizes (local units, 1080p reference).
	constexpr float CardW = 244.f;
	constexpr float CardH = 128.f;
	constexpr float CardGap = 8.f;
	constexpr float BottomMargin = 12.f;
	constexpr float SelectedRaise = 6.f;
	constexpr float Pad = 9.f;
	constexpr int32 MaxAmmoPips = 20;

	// ---- Status colours, tuned to the palette.
	const FLinearColor Shock = Hex(196, 140, 255);
	const FLinearColor Info = Hex(127, 176, 255);
	const FLinearColor Orange = Hex(240, 137, 74);
	const FLinearColor HoldFire = Hex(230, 72, 56);

	FLinearColor A(FLinearColor C, float Alpha) { C.A *= Alpha; return C; }

	const TCHAR* CoverName(ECoverType Type)
	{
		switch (Type)
		{
		case ECoverType::Soft:       return TEXT("HAY");
		case ECoverType::LowWall:    return TEXT("LOW WALL");
		case ECoverType::WallCorner: return TEXT("CORNER");
		case ECoverType::Window:     return TEXT("WINDOW");
		case ECoverType::Tree:       return TEXT("TREE");
		default:                     return TEXT("");
		}
	}

	FString Clock(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}

	// ---- Kill feed.
	constexpr float FeedLifetime = 8.f;
	constexpr float FeedFade = 1.f;
	constexpr float FeedSlide = 0.15f;
	constexpr int32 FeedRows = 6;
	const FLinearColor Friendly = Hex(127, 176, 255);
	const FLinearColor Enemy = Hex(255, 138, 122);

	FString RankLine(const FKillFeedPlayer& P)
	{
		return P.Regiment.IsEmpty() ? P.Rank : FString::Printf(TEXT("%s [%s]"), *P.Rank, *P.Regiment);
	}

	FString ChanceLabel(float Percent)
	{
		const bool bWhole = FMath::IsNearlyEqual(Percent, FMath::RoundToFloat(Percent), 0.05f);
		return (Percent < 10.f && !bWhole) ? FString::Printf(TEXT("%.1f%%"), Percent) : FString::Printf(TEXT("%.0f%%"), Percent);
	}

	constexpr float NoticeLifetime = 6.f;
}

void USquadHUDWidget::Init(ASquadHUD& InHUD, ASquadPlayerController& InPC)
{
	HUD = &InHUD;
	PC = &InPC;
}

int32 USquadHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	ASquadPlayerController* P = PC.Get();
	ASquadHUD* H = HUD.Get();
	if (!P || !H)
	{
		return LayerId;
	}
	const FVector2D Size = FVector2D(Geo.GetLocalSize());
	const float Scale = FMath::Max(Geo.Scale, KINDA_SMALL_NUMBER);
	float MX = 0.f, MY = 0.f;
	P->GetMousePosition(MX, MY);
	const FVector2D Mouse(MX / Scale, MY / Scale); // Viewport pixels -> local units (the widget fills the viewport).

	const FSquadHUDPainter Painter(Out, Geo, LayerId + 1);
	if (P->IsTacticalMapOpen())
	{
		H->bSquadBarVisible = false; // GDD §13.1: the maximised map replaces the squad bar.
		H->SquadCards.Reset();
	}
	else
	{
		PaintSquadBar(Painter, Size, Mouse);
		PaintKillFeed(Painter, Size);
	}
	const float StatusBottom = PaintMatchStatus(Painter, Size);
	PaintNotices(Painter, Size, StatusBottom);
	return LayerId + 8;
}

// ==================================================================== Squad bar

void USquadHUDWidget::PaintSquadBar(const FSquadHUDPainter& P, const FVector2D& Size, const FVector2D& Mouse) const
{
	ASquadHUD* H = HUD.Get();
	TArray<ASoldier*, TInlineAllocator<4>> Soldiers;
	for (ASoldier* Soldier : PC->GetSquad())
	{
		if (Soldier)
		{
			Soldiers.Add(Soldier);
		}
	}
	H->SquadCards.Reset();
	H->bSquadBarVisible = Soldiers.Num() > 0;
	if (Soldiers.Num() == 0)
	{
		return;
	}
	const float Scale = P.Geo.Scale;
	const float Total = Soldiers.Num() * CardW + (Soldiers.Num() - 1) * CardGap;
	float X = FMath::Max(0.f, (Size.X - Total) * 0.5f);
	const float BaseY = Size.Y - BottomMargin - CardH;
	// The HUD works in viewport pixels (minimap and menu layout, the controller's clicks).
	H->SquadBarBox = FBox2D(FVector2D(X, BaseY - SelectedRaise) * Scale, FVector2D(X + Total, BaseY + CardH) * Scale);

	for (ASoldier* Soldier : Soldiers)
	{
		const float Y = Soldier->IsSelected() ? BaseY - SelectedRaise : BaseY;
		const FBox2D Box(FVector2D(X, Y), FVector2D(X + CardW, Y + CardH));
		PaintCard(P, *Soldier, X, Y, Box.IsInside(Mouse));
		ASquadHUD::FSquadCard& Card = H->SquadCards.AddDefaulted_GetRef();
		Card.Box = FBox2D(Box.Min * Scale, Box.Max * Scale);
		Card.Soldier = Soldier;
		X += CardW + CardGap;
	}
}

void USquadHUDWidget::PaintCard(const FSquadHUDPainter& P, const ASoldier& Soldier, float X, float Y, bool bHover) const
{
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 10.f);
	const bool bDead = Soldier.IsDead();
	const bool bSelected = Soldier.IsSelected();
	const ESoldierHealth Health = Soldier.GetHealthState();
	const FSlateFontInfo Label8 = Font(EFont::Label, 7);
	const FSlateFontInfo Label9 = Font(EFont::Label, 8);
	const FSlateFontInfo Num11 = Font(EFont::Numeric, 11);

	// ---- Panel: see-through over the battlefield, brass edge when selected, red pulse under fire.
	const FLinearColor Fill = bDead ? FLinearColor(0.01f, 0.01f, 0.01f, 0.35f)
		: A(PanelFill, bSelected ? 1.15f : bHover ? 1.1f : 1.05f);
	FLinearColor Outline = bHover ? A(Edge, 1.4f) : Edge;
	float OutlineW = 1.f;
	if (bSelected)
	{
		Outline = Accent;
		OutlineW = 2.f;
	}
	else if (Soldier.IsUnderFire() && !bDead)
	{
		Outline = A(Danger, 0.35f + 0.6f * Pulse);
	}
	P.Glass(X, Y, CardW, CardH, Fill, Outline, 10.f, bSelected); // GDD §13.4: amber line along the top when selected.
	(void)OutlineW;
	if (const float Flash = Soldier.GetDamageFlash(); Flash > 0.f)
	{
		P.Box(X, Y, CardW, CardH, A(Danger, 0.4f * Flash), 1);
	}

	FLinearColor HealthColor = Good;
	FString HealthText = TEXT("ACTIVE");
	switch (Health)
	{
	case ESoldierHealth::Stunned: HealthColor = Warn; HealthText = FString::Printf(TEXT("STUNNED %.1fs"), Soldier.GetStunRemaining()); break;
	case ESoldierHealth::Injured:
		HealthColor = Danger;
		HealthText = Soldier.GetBleedOutRemaining() <= 0.f ? FString(TEXT("INJURED"))
			: Soldier.IsBleedOutPaused() ? FString::Printf(TEXT("INJURED %ds (MEDIC)"), FMath::CeilToInt(Soldier.GetBleedOutRemaining()))
			: FString::Printf(TEXT("BLEEDING %ds"), FMath::CeilToInt(Soldier.GetBleedOutRemaining()));
		break;
	case ESoldierHealth::Dead: HealthColor = TextFaint; HealthText = TEXT("KIA"); break;
	default: break;
	}
	P.Box(X + 1.f, Y + 1.f, 3.f, CardH - 2.f, A(HealthColor, bDead ? 0.3f : 0.9f), 1);
	const bool bHoldFire = Soldier.IsHoldingFire();
	if (bHoldFire)
	{
		P.Box(X + 1.f, Y + 1.f, CardW - 2.f, 4.f, HoldFire, 1); // GDD §5.3: weapon safe.
	}

	// ---- Header: number badge, weapon, health.
	const float L = X + Pad;
	// Number badge: outlined in the soldier's colour, zero-padded, with the soldier's rank chevrons beside it (the
	// marks over its head and on its move destination, GDD §13), so the two can be matched at a glance.
	const FLinearColor BadgeColor = bDead ? TextFaint : FMath::Lerp(Soldier.SoldierColor, FLinearColor::White, 0.25f);
	P.Box(L, Y + 9.f, 26.f, 22.f, A(Soldier.SoldierColor, bDead ? 0.08f : 0.18f), 1);
	P.Frame(L, Y + 9.f, 26.f, 22.f, BadgeColor, 1.f, 2);
	P.TextCentred(FString::Printf(TEXT("%02d"), Soldier.GetSquadNumber()), Font(EFont::Numeric, 12), L + 13.f, Y + 11.f, BadgeColor);
	{
		const int32 Ranks = FMath::Clamp(Soldier.GetSquadNumber(), 1, 4);
		const float HalfW = 5.5f, Thick = 1.8f;
		const float StackH = HalfW * 0.6f + (Ranks - 1) * FMath::Max(HalfW * 0.62f, Thick + 2.f);
		P.Chevrons(Ranks, L + 37.f, Y + 20.f - StackH * 0.5f, HalfW, Thick,bDead ? TextFaint : (bSelected ? Accent : TextHi));
	}
	const UWeaponData* Weapon = Soldier.GetWeaponData();
	P.Text(SquadLoot::WeaponName(Weapon).ToUpper(), Font(EFont::Heading, 12), L + 47.f, Y + 11.f, bDead ? TextFaint : TextHi);
	P.TextRight(HealthText, Label8, X + CardW - Pad, Y + 14.f, Health == ESoldierHealth::Active ? A(Good, 0.9f) : HealthColor);

	if (bDead)
	{
		P.TextCentred(TEXT("KILLED IN ACTION"), Font(EFont::Heading, 13), X + CardW * 0.5f, Y + CardH * 0.5f, TextFaint);
		return;
	}
	P.Box(L, Y + 38.f, CardW - 2.f * Pad, 1.f, A(Edge, 0.6f), 1);

	// ---- Ammo: loaded / spare, then a pip per round (or a belt bar, the reload bar, NO AMMO).
	const int32 Loaded = Soldier.GetMagazineAmmo();
	const int32 Spare = Soldier.GetReserveAmmo();
	const int32 Capacity = Weapon ? FMath::Max(1, Weapon->MagazineCapacity) : 8;
	const float AmmoY = Y + 42.f;
	const FString LoadedText = FString::Printf(TEXT("%02d"), Loaded);
	const FLinearColor LoadedColor = Loaded == 0 ? Danger : (Loaded * 4 <= Capacity ? Warn : TextHi);
	const FVector2D LoadedSize = P.Text(LoadedText, Font(EFont::Numeric, 20), L + 2.f, AmmoY - 2.f, LoadedColor);
	const FString SpareText = FString::Printf(TEXT("/%03d"), Spare);
	const FVector2D SpareSize = P.Text(SpareText, Num11, L + 4.f + LoadedSize.X, AmmoY + 8.f, Spare == 0 ? Danger : TextLo);

	const float PipX = FMath::Max(L + 76.f, L + 10.f + LoadedSize.X + SpareSize.X);
	const float PipArea = X + CardW - Pad - PipX;
	const float PipH = 12.f;
	const float PipY = AmmoY + 7.f;
	if (Soldier.IsReloading())
	{
		P.Box(PipX, PipY, PipArea, PipH, Track, 1);
		P.Box(PipX, PipY, PipArea * Soldier.GetReloadProgress(), PipH, A(Info, 0.75f), 1);
		P.TextCentred(TEXT("RELOADING"), Label8, PipX + PipArea * 0.5f, PipY + 1.f, FLinearColor::White);
	}
	else if (Loaded == 0 && Spare == 0)
	{
		P.Box(PipX, PipY, PipArea, PipH, A(Danger, 0.18f + 0.12f * Pulse), 1);
		P.TextCentred(TEXT("NO AMMO"), Label8, PipX + PipArea * 0.5f, PipY + 1.f, Danger);
	}
	else if (Capacity > MaxAmmoPips)
	{
		P.Box(PipX, PipY, PipArea, PipH, Track, 1); // GDD §6.1: a belt, as a bar.
		P.Box(PipX, PipY, PipArea * FMath::Clamp(static_cast<float>(Loaded) / Capacity, 0.f, 1.f), PipH, A(Accent, 0.95f), 1);
	}
	else
	{
		const float PipGap = 3.f;
		const float PipW = FMath::Min(12.f, (PipArea - (Capacity - 1) * PipGap) / Capacity);
		for (int32 I = 0; I < Capacity; ++I)
		{
			if (I < Loaded)
			{
				P.Box(PipX + I * (PipW + PipGap), PipY, PipW, PipH, Accent, 1);
			}
			else
			{
				P.Frame(PipX + I * (PipW + PipGap), PipY, PipW, PipH, Track, 1.f, 1); // Empty rounds: outlined.
			}
		}
	}

	// ---- Kit: grenades, medkits, stance.
	const float KitY = Y + 70.f;
	P.Box(L + 3.f, KitY + 3.f, 9.f, 11.f, FLinearColor(0.42f, 0.48f, 0.26f, 0.95f), 1);
	P.Box(L + 5.f, KitY + 1.f, 5.f, 2.f, FLinearColor(0.25f, 0.28f, 0.16f, 0.95f), 1);
	P.Text(FString::Printf(TEXT("x%d"), Soldier.GetGrenades()), Num11, L + 16.f, KitY + 1.f, Soldier.GetGrenades() > 0 ? TextHi : TextFaint);
	const float MedX = L + 58.f;
	P.Box(MedX, KitY + 2.f, 12.f, 12.f, FLinearColor(0.9f, 0.88f, 0.82f, 0.9f), 1);
	P.Box(MedX + 5.f, KitY + 4.f, 2.f, 8.f, FLinearColor(0.85f, 0.12f, 0.1f, 1.f), 2);
	P.Box(MedX + 2.f, KitY + 7.f, 8.f, 2.f, FLinearColor(0.85f, 0.12f, 0.1f, 1.f), 2);
	P.Text(FString::Printf(TEXT("x%d"), Soldier.GetMedkits()), Num11, MedX + 16.f, KitY + 1.f, Soldier.GetMedkits() > 0 ? TextHi : TextFaint);
	static const TCHAR* StanceNames[] = { TEXT("STANDING"), TEXT("CROUCHED"), TEXT("PRONE") };
	P.TextRight(StanceNames[static_cast<int32>(Soldier.GetEffectiveStance())], Label8, X + CardW - Pad, KitY + 3.f, TextLo);

	// ---- Stress (GDD §8.1) with the tier thresholds ticked.
	const float StressY = Y + 92.f;
	P.Text(TEXT("STRESS"), Font(EFont::Label, 6), L + 2.f, StressY - 3.f, TextFaint);
	const USoldierData* Data = Soldier.GetSoldierData();
	const float MaxStress = Data ? FMath::Max(1.f, Data->MaxStress) : 100.f;
	const float BarX = L + 46.f;
	const float BarW = X + CardW - Pad - BarX;
	FLinearColor StressColor = Good;
	switch (Soldier.GetStressTier())
	{
	case EStressTier::Minor:   StressColor = Warn; break;
	case EStressTier::Major:   StressColor = Orange; break;
	case EStressTier::Shocked: StressColor = A(Shock, 0.7f + 0.3f * Pulse); break;
	default: break;
	}
	// Segmented meter: 10 segments, lit up to the stress level.
	{
		constexpr int32 Segments = 10;
		const float SegGap = 2.f, SegW = (BarW - (Segments - 1) * SegGap) / Segments;
		const float Lit = FMath::Clamp(Soldier.GetStress() / MaxStress, 0.f, 1.f) * Segments;
		for (int32 S = 0; S < Segments; ++S)
		{
			const float SegX = BarX + S * (SegW + SegGap);
			P.Box(SegX, StressY, SegW, 5.f, Track, 1);
			if (Lit > S)
			{
				P.Box(SegX, StressY, SegW * FMath::Clamp(Lit - S, 0.f, 1.f), 5.f, StressColor, 2);
			}
		}
	}
	if (Data)
	{
		for (const float Threshold : { Data->MinorStressThreshold, Data->MajorStressThreshold })
		{
			P.Box(BarX + BarW * FMath::Clamp(Threshold / MaxStress, 0.f, 1.f) - 0.5f, StressY - 1.f, 1.f, 7.f, FLinearColor(0.f, 0.f, 0.f, 0.8f), 3);
		}
	}

	// ---- Status tags: the most urgent first, as many as fit.
	TArray<TPair<FString, FLinearColor>, TInlineAllocator<8>> Chips;
	if (Soldier.IsShocked()) { Chips.Emplace(TEXT("SHOCKED"), Shock); }
	if (Soldier.IsUnderFire()) { Chips.Emplace(TEXT("UNDER FIRE"), A(Danger, 0.6f + 0.4f * Pulse)); }
	if (Soldier.IsBeingDragged()) { Chips.Emplace(TEXT("DRAGGED"), Info); }
	if (const ASoldier* Dragged = Soldier.GetDraggedSoldier()) { Chips.Emplace(FString::Printf(TEXT("DRAGGING %d"), Dragged->GetSquadNumber()), Info); }
	if (const ASoldier* Patient = Soldier.GetMedkitPatient())
	{
		Chips.Emplace(Soldier.IsApplyingMedkit()
			? FString::Printf(TEXT("MEDKIT %d  %.0fs"), Patient->GetSquadNumber(), FMath::CeilToFloat(Soldier.GetMedkitRemaining()))
			: FString::Printf(TEXT("TO MEDIC %d"), Patient->GetSquadNumber()), Good);
	}
	if (const ASoldier* Medic = Soldier.IsInjured() ? Soldier.GetTreatedBy() : nullptr)
	{
		Chips.Emplace(Medic->IsApplyingMedkit() ? FString::Printf(TEXT("TREATED  %.0fs"), FMath::CeilToFloat(Medic->GetMedkitRemaining()))
			: FString(TEXT("MEDIC COMING")), Good);
	}
	if (Soldier.IsThrowingGrenade()) { Chips.Emplace(TEXT("GRENADE OUT"), Warn); }
	if (Soldier.IsSettingUpWeapon())
	{
		Chips.Emplace(FString::Printf(TEXT("SETTING UP  %.0fs"), FMath::CeilToFloat(Soldier.GetSetupRemaining())), Warn);
	}
	else if (Soldier.IsWeaponSetUp())
	{
		Chips.Emplace(TEXT("MG SET UP"), Good);
	}
	if (const float HitChance = Soldier.GetCurrentHitChance(); HitChance >= 0.f)
	{
		Chips.Emplace(FString::Printf(TEXT("FIRING %.0f%%"), HitChance), Accent);
	}
	const ECoverType Cover = Soldier.GetLeaningCoverType();
	if (Cover != ECoverType::None)
	{
		Chips.Emplace(FString::Printf(TEXT("COVER: %s"), CoverName(Cover)), Good);
		if (Soldier.IsSpottedByEnemy()) { Chips.Emplace(TEXT("SPOTTED"), Orange); }
	}
	else if (Soldier.IsSpottedByEnemy())
	{
		Chips.Emplace(TEXT("EXPOSED"), Orange);
	}
	if (Soldier.IsMoving()) { Chips.Emplace(TEXT("MOVING"), Info); }
	if (Chips.Num() == 0 && !bHoldFire)
	{
		Chips.Emplace(Soldier.CanAct() ? TEXT("READY") : TEXT("DOWN"), TextFaint);
	}

	const float ChipY = Y + 105.f;
	const float ChipH = 16.f;
	float ChipX = L;
	if (bHoldFire)
	{
		const float W = P.Measure(TEXT("HOLD FIRE"), Label8).X + 10.f;
		P.Box(ChipX, ChipY, W, ChipH, HoldFire, 1);
		P.Text(TEXT("HOLD FIRE"), Label8, ChipX + 5.f, ChipY + 2.f, FLinearColor::White);
		ChipX += W + 4.f;
	}
	for (const TPair<FString, FLinearColor>& Chip : Chips)
	{
		const float W = P.Measure(Chip.Key, Label8).X + 10.f;
		if (ChipX + W > X + CardW - Pad)
		{
			break;
		}
		P.Box(ChipX, ChipY, W, ChipH, A(Chip.Value, 0.20f), 1);
		P.Box(ChipX, ChipY + ChipH - 2.f, W, 2.f, Chip.Value, 2);
		FLinearColor TextColor = Chip.Value;
		TextColor.A = 1.f;
		P.Text(Chip.Key, Label8, ChipX + 5.f, ChipY + 2.f, TextColor);
		ChipX += W + 4.f;
	}
	(void)Label9;
}

// ==================================================================== Score bar, VP hold, result

float USquadHUDWidget::PaintMatchStatus(const FSquadHUDPainter& P, const FVector2D& Size) const
{
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	if (!GS || GS->IsDeployment() || GS->GetPhase() == EMatchPhase::Waiting)
	{
		return 12.f; // GDD §10.7: the pre-deployment banner replaces the score bar.
	}
	const ESquadTeam Mine = PC->PlayerTeam;
	const int32 Allied = GS->GetScore(ESquadTeam::Allies);
	const int32 Axis = GS->GetScore(ESquadTeam::Axis);

	// ---- Score bar: Allied score left, Axis right, the clock between, a tug-of-war bar along the bottom.
	const float W = 440.f, H = 46.f;
	const float X0 = (Size.X - W) * 0.5f, Y0 = 10.f;
	P.Glass(X0, Y0, W, H, PanelFill, Edge, 10.f);
	const FSlateFontInfo TeamFont = Font(EFont::Label, 9);
	const FSlateFontInfo ScoreFont = Font(EFont::Numeric, 20);
	P.Text(TEXT("ALLIES"), TeamFont, X0 + 14.f, Y0 + 10.f, A(TeamText(ESquadTeam::Allies), Mine == ESquadTeam::Allies ? 1.f : 0.7f));
	P.Text(FString::Printf(TEXT("%03d"), Allied), ScoreFont, X0 + 78.f, Y0 + 6.f, Mine == ESquadTeam::Allies ? TextHi : TextLo);
	P.TextRight(TEXT("AXIS"), TeamFont, X0 + W - 14.f, Y0 + 10.f, A(TeamText(ESquadTeam::Axis), Mine == ESquadTeam::Axis ? 1.f : 0.7f));
	P.TextRight(FString::Printf(TEXT("%03d"), Axis), ScoreFont, X0 + W - 64.f, Y0 + 6.f, Mine == ESquadTeam::Axis ? TextHi : TextLo);
	if (GS->HasMatchTimeLimit())
	{
		// The clock in an amber-edged window; it fills amber in the last minute.
		const float Left = GS->GetMatchTimeRemaining();
		const FSlateFontInfo ClockFont = Font(EFont::Numeric, 15);
		const FString ClockStr = Clock(Left);
		const float CW = P.Measure(ClockStr, ClockFont).X + 16.f, CX = X0 + (W - CW) * 0.5f, CY = Y0 + 7.f;
		const bool bLastMinute = Left <= 60.f;
		P.Box(CX, CY, CW, 24.f, bLastMinute ? A(Accent, 0.9f) : A(Accent, 0.10f), 1);
		P.Frame(CX, CY, CW, 24.f, A(Accent, 0.6f), 1.f, 2);
		P.TextCentred(ClockStr, ClockFont, X0 + W * 0.5f, CY + 2.f, bLastMinute ? Hex(18, 22, 24) : Accent);
	}
	const int32 Total = Allied + Axis;
	const float AlliedShare = Total > 0 ? static_cast<float>(Allied) / Total : 0.5f;
	const float BarY = Y0 + H - 6.f, BarW = W - 2.f;
	P.Box(X0 + 1.f, BarY, BarW * AlliedShare, 5.f, TeamColor(ESquadTeam::Allies), 1);
	P.Box(X0 + 1.f + BarW * AlliedShare, BarY, BarW * (1.f - AlliedShare), 5.f, TeamColor(ESquadTeam::Axis), 1);
	P.Box(X0 + W * 0.5f - 1.f, BarY - 2.f, 2.f, 7.f, A(TextHi, 0.85f), 2);
	float Bottom = Y0 + H;

	// ---- VP hold strip (GDD §11).
	if (GS->IsVPHeld() && !GS->IsMatchOver())
	{
		const ESquadTeam Holder = GS->GetVPHoldingTeam();
		const FString Str = FString::Printf(TEXT("%s HOLD ALL VICTORY POINTS   %s"), TeamName(Holder), *Clock(GS->GetVPHoldRemaining()));
		const FSlateFontInfo F = Font(EFont::Heading, 13);
		const FVector2D TS = P.Measure(Str, F);
		const float SW = TS.X + 28.f, SX = (Size.X - SW) * 0.5f, SY = Bottom + 6.f;
		P.Panel(SX, SY, SW, TS.Y + 10.f, A(PanelFill, 0.85f), A(TeamColor(Holder), 0.6f));
		P.Box(SX + 1.f, SY + TS.Y + 7.f, SW - 2.f, 2.f, TeamColor(Holder), 1);
		P.TextCentred(Str, F, Size.X * 0.5f, SY + 4.f, Holder == Mine ? Friendly : Enemy);
		Bottom = SY + TS.Y + 10.f;
	}

	// ---- Result band, until the debrief (GDD §11.4) replaces it.
	if (GS->IsMatchOver() && !GS->GetDebrief().bValid)
	{
		const bool bDraw = GS->IsDraw();
		const bool bWon = !bDraw && GS->GetWinningTeam() == Mine;
		const FLinearColor C = bDraw ? TextHi : bWon ? Accent : Danger;
		const float BY = Size.Y * 0.34f, BH = 120.f;
		P.Box(0.f, BY, Size.X, BH, FLinearColor(0.f, 0.f, 0.f, 0.65f));
		P.Box(0.f, BY, Size.X, 2.f, A(C, 0.8f), 1);
		P.Box(0.f, BY + BH - 2.f, Size.X, 2.f, A(C, 0.8f), 1);
		P.TextCentred(bDraw ? TEXT("DRAW") : bWon ? TEXT("VICTORY") : TEXT("DEFEAT"), Font(EFont::Display, 48), Size.X * 0.5f, BY + 18.f, C);
		P.TextCentred(TEXT("PREPARING AFTER-ACTION REPORT"), Font(EFont::Label, 9), Size.X * 0.5f, BY + 88.f, TextLo);
	}
	return Bottom;
}

// ==================================================================== Kill feed

void USquadHUDWidget::PaintKillFeed(const FSquadHUDPainter& P, const FVector2D& Size) const
{
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	if (!GS || GS->GetKillFeed().Num() == 0)
	{
		return;
	}
	const float Now = GetWorld()->GetRealTimeSeconds();
	const FSlateFontInfo RankFont = Font(EFont::Label, 7);
	const FSlateFontInfo NameFont = Font(EFont::Body, 12);
	const FSlateFontInfo ChanceFont = Font(EFont::Numeric, 13);
	const FSlateFontInfo WeaponFont = Font(EFont::Label, 6);
	const TArray<ASquadGameState::FKillFeedItem>& Items = GS->GetKillFeed();
	float Y = 14.f;
	int32 Rows = 0;
	for (int32 I = Items.Num() - 1; I >= 0 && Rows < FeedRows; --I)
	{
		const ASquadGameState::FKillFeedItem& Item = Items[I];
		const float Age = Now - Item.ReceivedTime;
		if (Age > FeedLifetime)
		{
			break;
		}
		const float Alpha = FMath::Clamp((FeedLifetime - Age) / FeedFade, 0.f, 1.f);
		const float Slide = 1.f - FMath::Clamp(Age / FeedSlide, 0.f, 1.f);
		const FKillFeedEntry& E = Item.Entry;
		const FString KillerRank = RankLine(E.Killer), VictimRank = RankLine(E.Victim);
		const FString Chance = ChanceLabel(E.ChancePercent);
		const bool bExplosive = E.Method != EKillMethod::Rifle;
		FString WeaponLabel = E.Method == EKillMethod::C4 ? FString(TEXT("C4")) : bExplosive ? FString(TEXT("GRENADE")) : E.WeaponName.ToUpper();
		if (E.bBledOut)
		{
			WeaponLabel = WeaponLabel.IsEmpty() ? FString(TEXT("BLED OUT")) : WeaponLabel + TEXT(" - BLED OUT");
		}

		const float KillerW = FMath::Max(P.Measure(KillerRank, RankFont).X, P.Measure(E.Killer.Name, NameFont).X);
		const float VictimW = FMath::Max(P.Measure(VictimRank, RankFont).X, P.Measure(E.Victim.Name, NameFont).X);
		const float IconW = bExplosive ? 16.f : 40.f;
		const float ChanceW = P.Measure(Chance, ChanceFont).X;
		const float TopW = IconW + 5.f + ChanceW;
		const float WeaponW = FMath::Max(TopW, P.Measure(WeaponLabel, WeaponFont).X);
		const float Gap = 12.f, PadX = 11.f, RowH = 40.f;
		const float RowW = PadX * 2.f + KillerW + VictimW + WeaponW + Gap * 2.f;
		const float X = Size.X - 16.f - RowW + Slide * RowW * 0.5f;
		const bool bKillerFriendly = E.Killer.Team == PC->PlayerTeam;
		const bool bVictimFriendly = E.Victim.Team == PC->PlayerTeam;

		P.Panel(X, Y, RowW, RowH, A(PanelFill, 0.72f * Alpha), A(Edge, Alpha));
		P.Box(X + 1.f, Y + 1.f, 3.f, RowH - 2.f, A(bKillerFriendly ? Friendly : Enemy, 0.9f * Alpha), 1);

		const float KillerRight = X + PadX + KillerW;
		P.TextRight(KillerRank, RankFont, KillerRight, Y + 5.f, A(TextLo, Alpha));
		P.TextRight(E.Killer.Name, NameFont, KillerRight, Y + 17.f, A(bKillerFriendly ? Friendly : Enemy, Alpha));

		const float WX = KillerRight + Gap + (WeaponW - TopW) * 0.5f;
		const float IY = Y + 6.f;
		const FLinearColor Light = A(TextHi, Alpha), Dark = A(TextFaint, Alpha);
		auto R = [&](float LX, float LY, float LW, float LH, const FLinearColor& C) { P.Box(WX + LX, IY + LY, LW, LH, C, 1); };
		if (bExplosive)
		{
			R(2.f, 5.f, 12.f, 13.f, Light); R(3.f, 4.f, 10.f, 1.f, Light); R(3.f, 18.f, 10.f, 1.f, Light);
			R(2.f, 9.f, 12.f, 1.f, Dark); R(2.f, 13.f, 12.f, 1.f, Dark); R(7.5f, 5.f, 1.f, 13.f, Dark);
			R(5.f, 1.f, 6.f, 3.f, Light); R(11.f, 1.f, 3.f, 2.f, Light); R(13.f, 3.f, 2.f, 8.f, Light);
			R(0.f, 0.f, 4.f, 1.f, Light); R(0.f, 0.f, 1.f, 3.f, Light); R(0.f, 3.f, 4.f, 1.f, Light); R(4.f, 0.f, 1.f, 4.f, Light);
		}
		else
		{
			R(0.f, 6.f, 4.f, 8.f, Light); R(4.f, 7.f, 6.f, 5.f, Light); R(10.f, 6.f, 8.f, 4.f, Light);
			R(18.f, 7.f, 14.f, 3.f, Light); R(32.f, 7.5f, 8.f, 1.5f, Light); R(37.f, 5.5f, 1.f, 2.f, Light);
			R(15.f, 4.5f, 3.f, 1.5f, Light); R(12.f, 10.f, 1.f, 3.f, Light); R(12.f, 13.f, 4.f, 1.f, Light);
			R(16.f, 10.f, 1.f, 4.f, Light); R(18.f, 9.f, 14.f, 1.f, Dark);
		}
		P.Text(Chance, ChanceFont, WX + IconW + 5.f, IY + 1.f, A(Accent, Alpha));
		P.TextCentred(WeaponLabel, WeaponFont, KillerRight + Gap + WeaponW * 0.5f, Y + RowH - 13.f, A(TextFaint, Alpha));

		const float VictimX = KillerRight + Gap + WeaponW + Gap;
		P.Text(VictimRank, RankFont, VictimX, Y + 5.f, A(TextLo, Alpha));
		P.Text(E.Victim.Name, NameFont, VictimX, Y + 17.f, A(bVictimFriendly ? Friendly : Enemy, Alpha));

		Y += RowH + 4.f;
		++Rows;
	}
}

// ==================================================================== Notices

void USquadHUDWidget::PaintNotices(const FSquadHUDPainter& P, const FVector2D& Size, float Top) const
{
	const ASquadHUD* H = HUD.Get();
	if (!H || H->Notices.Num() == 0)
	{
		return;
	}
	const float Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	const FSlateFontInfo F = Font(EFont::Heading, 12);
	float Y = FMath::Max(Top + 8.f, 64.f);
	for (int32 I = H->Notices.Num() - 1; I >= 0; --I)
	{
		const ASquadHUD::FNotice& N = H->Notices[I];
		const float Age = Now - N.Time;
		const float Alpha = FMath::Clamp(NoticeLifetime - Age, 0.f, 1.f) * FMath::Clamp(Age / 0.15f, 0.f, 1.f);
		if (Alpha <= 0.f)
		{
			continue;
		}
		const FString Str = N.Text.ToUpper();
		const FVector2D TS = P.Measure(Str, F);
		const float W = TS.X + 30.f, X = (Size.X - W) * 0.5f, NH = TS.Y + 10.f;
		P.Panel(X, Y, W, NH, A(PanelFill, 0.88f * Alpha), A(Edge, Alpha));
		P.Box(X + 1.f, Y + 1.f, 3.f, NH - 2.f, A(N.Color, Alpha), 1);
		P.Text(Str, F, X + 18.f, Y + 5.f, A(N.Color, Alpha));
		Y += NH + 4.f;
	}
}
