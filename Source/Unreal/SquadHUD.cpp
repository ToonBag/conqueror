#include "SquadHUD.h"

#include "LootSystem.h"
#include "Soldier.h"
#include "SoldierData.h"
#include "SquadGameState.h"
#include "SquadJoinError.h"
#include "SquadDebriefWidget.h"
#include "SquadDeployWidget.h"
#include "SquadMatchMenuWidget.h"
#include "SquadHUDWidget.h"
#include "SquadUIStyle.h"
#include "SquadPlayerController.h"
#include "MapZoneColors.h"
#include "WeaponData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr float PanelWidth = 860.f;
	constexpr float ColumnWidth = 400.f;
	constexpr float Padding = 20.f;
	constexpr float RowHeight = 26.f;
	constexpr float ButtonWidth = 70.f;
	constexpr float TitleHeight = 40.f;
	constexpr float FooterHeight = 64.f;
	/** Squad-bar cards draw one pip per round up to this magazine size, and a fill bar above it (MG belts). */
	constexpr int32 MaxAmmoPips = 20;

	const FLinearColor PanelColor = SquadUI::PanelFill; // GDD §13.4: the style kit's tokens
	const FLinearColor TitleColor = SquadUI::PanelRaised;
	const FLinearColor HeaderText = SquadUI::Accent;
	const FLinearColor NormalText = SquadUI::TextHi;
	const FLinearColor DimText = SquadUI::TextLo;
	const FLinearColor ErrorText = SquadUI::Danger;
	const FLinearColor ButtonColor = SquadUI::Hex(48, 38, 18, 0.95f);
	const FLinearColor ButtonHover = SquadUI::Hex(120, 88, 30, 0.95f);
	const FLinearColor ButtonDisabled = SquadUI::Hex(30, 34, 36, 0.9f);
}

void ASquadHUD::DrawHUD()
{
	Super::DrawHUD();

	Buttons.Reset();
	bPanelVisible = false;
	bMinimapVisible = false;
	TacButtons.Reset();
	bTacMapVisible = false;
	ContextItemBoxes.Reset();
	bContextMenuVisible = false;
	DebugButtonBoxes.Reset();
	bDebugMenuVisible = false;
	bAudioVisible = false;

	ASquadPlayerController* PC = Cast<ASquadPlayerController>(GetOwningPlayerController());
	if (!PC || !Canvas)
	{
		return;
	}
	LastScale = FMath::Clamp(Canvas->ClipY / 1080.f, 0.9f, 1.5f);
	UpdateDebrief(*PC);
	UpdateDeployWidget(*PC);
	UpdateHUDWidget(*PC); // GDD §13.4: squad bar, score bar, kill feed and notices (UMG).
	UpdateMatchMenu(*PC); // GDD §13: Esc menu, over everything else.
	if (DebriefWidget && DebriefWidget->IsReportShown())
	{
		bSquadBarVisible = false;
		SquadCards.Reset();
		// GDD §11.4: the debrief covers the screen; the canvas panels would only show through it.
		DrawDebugMenu(*PC);
		return;
	}
	UpdatePlanNotices(*PC);
	DrawMovePaths(*PC); // Under the aim lines and panels.
	DrawDeployMoves(*PC); // GDD §10.7: queued moves out of the DZ.
	DrawAimLines(*PC); // Under the panels.
	if (!PC->IsTacticalMapOpen())
	{
		DrawBattlefieldOverlays(*PC); // Move range, cover preview, cover vision cones: under the plan marks.
		DrawWorldPlan(*PC); // GDD §13.2: plan marks and pings on the battlefield, under the panels.
		DrawBuildOverlays(*PC); // GDD §13.3: placement progress over soldiers.
		DrawSquadRanks(*PC); // GDD §13: which soldier is 1-4 (rank chevrons over its head).
		DrawInjuryMarkers(*PC); // GDD §13.4: medical cross and bleed-out timer over injured friendlies.
		DrawSelectionBox(*PC);
	}
	if (PC->IsTacticalMapOpen())
	{
		// GDD §13.1: the maximised map replaces the squad bar, minimap and loot menu while it is open.
		DrawTacticalMap(*PC);
	}
	else
	{
		DrawMinimap(*PC); // Sized to stay clear of the squad bar (laid out by the HUD widget last frame).
		if (PC->IsLootMenuOpen())
		{
			DrawLootMenu(*PC);
		}
		if (PC->IsContextMenuOpen())
		{
			DrawContextMenu(*PC); // On top of the panels, at the cursor.
		}
	}
	DrawCommandUI(*PC); // Command wheel over the panels.
	DrawAudioControls(*PC);
	DrawDebugMenu(*PC);
	DrawJoinError();
}

void ASquadHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DebriefWidget)
	{
		DebriefWidget->RemoveFromParent();
		DebriefWidget = nullptr;
	}
	if (HUDWidget)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}
	if (DeployWidget)
	{
		DeployWidget->RemoveFromParent();
		DeployWidget = nullptr;
	}
	if (MatchMenuWidget)
	{
		MatchMenuWidget->RemoveFromParent();
		MatchMenuWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ASquadHUD::UpdateHUDWidget(ASquadPlayerController& PC)
{
	if (!HUDWidget && PC.IsLocalController())
	{
		HUDWidget = CreateWidget<USquadHUDWidget>(&PC, USquadHUDWidget::StaticClass());
		if (HUDWidget)
		{
			HUDWidget->Init(*this, PC);
			HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); // Clicks go to the controller, as before.
			HUDWidget->AddToViewport(10);
		}
	}
	if (HUDWidget)
	{
		const bool bShow = !(DebriefWidget && DebriefWidget->IsReportShown());
		const ESlateVisibility Want = bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (HUDWidget->GetVisibility() != Want)
		{
			HUDWidget->SetVisibility(Want);
		}
	}
}

void ASquadHUD::UpdateMatchMenu(ASquadPlayerController& PC)
{
	const bool bOpen = PC.IsMatchMenuOpen() && PC.IsLocalController();
	if (bOpen && !MatchMenuWidget)
	{
		MatchMenuWidget = CreateWidget<USquadMatchMenuWidget>(&PC, USquadMatchMenuWidget::StaticClass());
		if (MatchMenuWidget)
		{
			MatchMenuWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			MatchMenuWidget->AddToViewport(60);
		}
	}
	else if (!bOpen && MatchMenuWidget)
	{
		MatchMenuWidget->RemoveFromParent();
		MatchMenuWidget = nullptr;
	}
}

void ASquadHUD::UpdateDeployWidget(ASquadPlayerController& PC)
{
	const bool bDeploy = ASquadGameState::IsDeploymentPhase(this) && PC.IsLocalController();
	if (bDeploy && !DeployWidget)
	{
		DeployWidget = CreateWidget<USquadDeployWidget>(&PC, USquadDeployWidget::StaticClass());
		if (DeployWidget)
		{
			DeployWidget->Init(PC);
			DeployWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			DeployWidget->AddToViewport(40);
		}
	}
	else if (!bDeploy && DeployWidget)
	{
		DeployWidget->RemoveFromParent();
		DeployWidget = nullptr;
		if (PC.IsTacticalMapOpen())
		{
			PC.SetTacticalMapOpen(false); // Combat starts on the battlefield.
		}
	}
}

void ASquadHUD::UpdateDebrief(ASquadPlayerController& PC)
{
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	if (DebriefWidget || !GS || !GS->IsMatchOver() || !GS->GetDebrief().bValid || !PC.IsLocalController())
	{
		return;
	}
	DebriefWidget = CreateWidget<USquadDebriefWidget>(&PC, USquadDebriefWidget::StaticClass());
	if (DebriefWidget)
	{
		DebriefWidget->Init(*GS, PC.PlayerTeam, PC.PlayerSquadId);
		DebriefWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		DebriefWidget->AddToViewport(50);
	}
}

void ASquadHUD::DrawJoinError()
{
	// Only on the local map the engine falls back to after a failed join; a connected client has joined fine.
	const USquadJoinError* JoinError = GetNetMode() == NM_Standalone ? USquadJoinError::Get(this) : nullptr;
	if (!JoinError || JoinError->GetMessage().IsEmpty())
	{
		return;
	}
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	UFont* Small = GEngine ? GEngine->GetSmallFont() : nullptr;
	const float S = FMath::Clamp(Canvas->ClipY / 1080.f, 0.9f, 1.5f);
	TArray<FString> Lines;
	JoinError->GetMessage().ParseIntoArray(Lines, TEXT(". "));
	Lines.Insert(TEXT("NOT CONNECTED: this is an offline copy of the map."), 0);

	float BoxW = 0.f;
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Lines[i], TW, TH, i == 0 ? Font : Small, i == 0 ? S : 1.2f * S);
		BoxW = FMath::Max(BoxW, TW);
	}
	BoxW += 40.f * S;
	const float LineH = 26.f * S;
	const float BoxH = 24.f * S + LineH * Lines.Num();
	const float X0 = (Canvas->ClipX - BoxW) * 0.5f;
	const float Y0 = Canvas->ClipY * 0.3f;
	DrawRect(FLinearColor(0.08f, 0.01f, 0.01f, 0.85f), X0, Y0, BoxW, BoxH);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		float TW = 0.f, TH = 0.f;
		UFont* LineFont = i == 0 ? Font : Small;
		const float Scale = i == 0 ? S : 1.2f * S;
		GetTextSize(Lines[i], TW, TH, LineFont, Scale);
		DrawText(Lines[i], i == 0 ? FLinearColor(1.f, 0.45f, 0.35f) : FLinearColor(0.95f, 0.93f, 0.9f),
			(Canvas->ClipX - TW) * 0.5f, Y0 + 12.f * S + LineH * i, LineFont, Scale);
	}
}

bool ASquadHUD::IsOverSquadBar(const FVector2D& ScreenPosition) const
{
	return bSquadBarVisible && SquadBarBox.IsInside(ScreenPosition);
}

ASoldier* ASquadHUD::GetSquadCardAt(const FVector2D& ScreenPosition) const
{
	for (const FSquadCard& Card : SquadCards)
	{
		if (Card.Box.IsInside(ScreenPosition))
		{
			return Card.Soldier.Get();
		}
	}
	return nullptr;
}

// ------------------------------------------------------------------------------------------------ Squad bar

namespace SquadBar
{
	// Sizes at 1080p; scaled with the screen height.
	constexpr float CardWidth = 244.f;
	constexpr float CardHeight = 128.f;
	constexpr float Gap = 8.f;
	constexpr float BottomMargin = 12.f;
	/** Selected cards sit this much higher than the rest. */
	constexpr float SelectedRaise = 6.f;
	constexpr float Pad = 8.f;

	// Fairly transparent so the battlefield shows through; selected cards are a little more solid.
	const FLinearColor CardBg(0.02f, 0.025f, 0.02f, 0.38f);
	const FLinearColor CardBgHover(0.04f, 0.05f, 0.035f, 0.48f);
	const FLinearColor CardBgSelected(0.10f, 0.11f, 0.05f, 0.58f);
	const FLinearColor CardBgDead(0.02f, 0.02f, 0.02f, 0.22f);
	const FLinearColor BorderIdle(1.f, 1.f, 1.f, 0.10f);
	const FLinearColor BorderSelected(1.f, 0.85f, 0.4f, 0.95f);
	const FLinearColor BorderDanger(1.f, 0.25f, 0.2f, 0.9f);

	const FLinearColor Text(0.92f, 0.92f, 0.9f, 1.f);
	const FLinearColor Dim(0.6f, 0.6f, 0.58f, 0.9f);
	const FLinearColor Gold(1.f, 0.85f, 0.4f, 1.f);
	const FLinearColor Good(0.55f, 0.88f, 0.45f, 1.f);
	const FLinearColor Warn(1.f, 0.85f, 0.25f, 1.f);
	const FLinearColor Danger(1.f, 0.32f, 0.27f, 1.f);
	const FLinearColor Shock(0.85f, 0.35f, 1.f, 1.f);
	const FLinearColor Info(0.5f, 0.78f, 1.f, 1.f);
	const FLinearColor Orange(1.f, 0.58f, 0.22f, 1.f);
	/** GDD §5.3 hold fire: the top stripe and the solid chip. */
	const FLinearColor HoldFire(0.86f, 0.16f, 0.12f, 1.f);

	const FLinearColor PipLoaded(1.f, 0.8f, 0.35f, 0.95f);
	const FLinearColor PipEmpty(1.f, 1.f, 1.f, 0.12f);
	const FLinearColor TrackBg(1.f, 1.f, 1.f, 0.10f);

	FLinearColor WithAlpha(FLinearColor C, float A) { C.A = A; return C; }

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
}

void ASquadHUD::DrawSelectionBox(ASquadPlayerController& PC)
{
	FVector2D Min, Max;
	if (!PC.GetSelectionBox(Min, Max))
	{
		return;
	}
	const FVector2D Size = Max - Min;
	DrawRect(SquadBar::WithAlpha(SquadUI::Accent, 0.08f), Min.X, Min.Y, Size.X, Size.Y);
	const FLinearColor Line = SquadBar::WithAlpha(SquadUI::Accent, 0.9f);
	const float T = 1.5f * LastScale;
	DrawLine(Min.X, Min.Y, Max.X, Min.Y, Line, T);
	DrawLine(Max.X, Min.Y, Max.X, Max.Y, Line, T);
	DrawLine(Max.X, Max.Y, Min.X, Max.Y, Line, T);
	DrawLine(Min.X, Max.Y, Min.X, Min.Y, Line, T);
}

void ASquadHUD::DrawAimLines(ASquadPlayerController& PC)
{
	using namespace SquadBar;

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	const float S = FMath::Clamp(Canvas->ClipY / 1080.f, 0.9f, 1.5f);

	for (const ASoldier* Soldier : PC.GetSquad())
	{
		const ASoldier* Target = Soldier ? Soldier->GetAttackTarget() : nullptr;
		if (!Target || Soldier->IsDead() || Target->IsDead() || Target->IsHidden())
		{
			continue;
		}
		// Project both ends; skip if either is behind the camera.
		const FVector From3 = Canvas->Project(Soldier->GetMuzzleLocation(), true);
		const FVector To3 = Canvas->Project(Target->GetAimPoint(), true);
		if (From3.Z <= 0.f || To3.Z <= 0.f)
		{
			continue;
		}
		const FVector2D From(From3.X, From3.Y);
		const FVector2D To(To3.X, To3.Y);
		const FVector2D Span = To - From;
		const float Length = Span.Size();
		if (Length < 4.f)
		{
			continue;
		}
		const FVector2D Dir = Span / Length;

		const bool bReloading = Soldier->IsReloading();
		const bool bAiming = Soldier->IsAiming();
		FLinearColor Color = bReloading ? WithAlpha(Dim, 0.45f) : (bAiming ? WithAlpha(Gold, 0.7f) : WithAlpha(Danger, 0.8f));
		if (Soldier->IsSelected())
		{
			Color.A = FMath::Min(1.f, Color.A + 0.2f);
		}
		const float Thickness = (bAiming || bReloading ? 1.5f : 2.f) * S;

		if (bAiming || bReloading)
		{
			// Dashes flowing from the muzzle toward the target.
			const float Dash = 10.f * S, GapLen = 7.f * S, Period = Dash + GapLen;
			const float Offset = bReloading ? 0.f : FMath::Fmod(Time * 60.f * S, Period);
			for (float D = Offset - Period; D < Length; D += Period)
			{
				const float A = FMath::Max(0.f, D), B = FMath::Min(Length, D + Dash);
				if (B > A)
				{
					DrawLine(From.X + Dir.X * A, From.Y + Dir.Y * A, From.X + Dir.X * B, From.Y + Dir.Y * B, Color, Thickness);
				}
			}
		}
		else
		{
			DrawLine(From.X, From.Y, To.X, To.Y, Color, Thickness);
		}

		// Target end: corner brackets round the aim point, closing in while aiming, plus the hit chance.
		const float Close = bAiming ? 0.5f + 0.5f * FMath::Sin(Time * 8.f) : 0.f;
		// Sized to the target on screen (about a body-width box), never smaller than a readable minimum.
		const FVector Top3 = Canvas->Project(Target->GetAimPoint() + FVector(0.f, 0.f, 40.f), true);
		const float TargetR = Top3.Z > 0.f ? FVector2D::Distance(FVector2D(Top3.X, Top3.Y), To) : 0.f;
		const float BaseR = FMath::Max(10.f * S, TargetR);
		const float R = BaseR * (1.f + 0.35f * Close), L = FMath::Max(5.f * S, BaseR * 0.4f);
		for (const FVector2D Corner : { FVector2D(-1, -1), FVector2D(1, -1), FVector2D(1, 1), FVector2D(-1, 1) })
		{
			const FVector2D P = To + Corner * R;
			DrawLine(P.X, P.Y, P.X - Corner.X * L, P.Y, Color, Thickness);
			DrawLine(P.X, P.Y, P.X, P.Y - Corner.Y * L, Color, Thickness);
		}
		const float HitChance = Soldier->GetCurrentHitChance();
		if (HitChance >= 0.f)
		{
			const FString Label = FString::Printf(TEXT("%d: %.0f%%"), Soldier->GetSquadNumber(), HitChance);
			DrawText(Label, WithAlpha(Color, 1.f), To.X + R + 4.f * S, To.Y - R - 4.f * S + (Soldier->GetSquadNumber() - 1) * 14.f * S,
				Font, 0.9f * S);
		}
	}
}

void ASquadHUD::DrawMovePaths(ASquadPlayerController& PC)
{
	using namespace SquadBar;

	if (PC.IsTacticalMapOpen())
	{
		return;
	}
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	const float S = FMath::Clamp(Canvas->ClipY / 1080.f, 0.9f, 1.5f);
	// Same red family as the flashing destination square, so the line reads as leading to it.
	const FLinearColor PathColor(1.f, 0.3f, 0.25f, 1.f);
	TArray<FVector> Route;
	TArray<FVector2D> Screen;

	// Move orders are private (like the destination square): only the player's own squad is drawn.
	for (const ASoldier* Soldier : PC.GetSquad())
	{
		if (!Soldier || Soldier->IsDead() || !Soldier->IsMoving())
		{
			continue;
		}
		Soldier->GetRemainingRoute(Route);
		if (Route.Num() < 2)
		{
			continue;
		}
		// Project the route just above the ground; skip the line if any point is behind the camera.
		Screen.Reset();
		bool bOnScreen = true;
		for (const FVector& P : Route)
		{
			const FVector P3 = Canvas->Project(P + FVector(0.f, 0.f, 3.f), true);
			if (P3.Z <= 0.f)
			{
				bOnScreen = false;
				break;
			}
			Screen.Add(FVector2D(P3.X, P3.Y));
		}
		if (!bOnScreen)
		{
			continue;
		}

		const FLinearColor Color = WithAlpha(PathColor, Soldier->IsSelected() ? 0.85f : 0.5f);
		const float Thickness = (Soldier->IsSelected() ? 2.5f : 1.8f) * S;

		// Dashes flowing along the route toward the destination, continuous round the corners.
		const float Dash = 9.f * S, GapLen = 6.f * S, Period = Dash + GapLen;
		float Travelled = Period - FMath::Fmod(Time * 45.f * S, Period);
		for (int32 I = 0; I + 1 < Screen.Num(); ++I)
		{
			const FVector2D A = Screen[I], B = Screen[I + 1];
			const float Length = FVector2D::Distance(A, B);
			if (Length < KINDA_SMALL_NUMBER)
			{
				continue;
			}
			const FVector2D Dir = (B - A) / Length;
			const float Phase = FMath::Fmod(Travelled, Period); // Where this leg starts in the dash pattern.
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

		// Arrowhead on the last leg, pointing into the destination cell.
		const FVector2D Tip = Screen.Last();
		FVector2D Back = Screen[Screen.Num() - 2] - Tip;
		if (Back.Normalize())
		{
			const float Head = 9.f * S;
			const FVector2D Side(-Back.Y, Back.X);
			const FVector2D L = Tip + (Back + Side * 0.6f) * Head, R = Tip + (Back - Side * 0.6f) * Head;
			DrawLine(Tip.X, Tip.Y, L.X, L.Y, Color, Thickness);
			DrawLine(Tip.X, Tip.Y, R.X, R.Y, Color, Thickness);
		}
	}
}





// ------------------------------------------------------------------------------------------------ Context menu

int32 ASquadHUD::GetContextMenuItemAt(const FVector2D& ScreenPosition) const
{
	if (!bContextMenuVisible)
	{
		return INDEX_NONE;
	}
	for (int32 i = 0; i < ContextItemBoxes.Num(); ++i)
	{
		if (ContextItemBoxes[i].IsInside(ScreenPosition))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void ASquadHUD::DrawContextMenu(ASquadPlayerController& PC)
{
	const ASquadPlayerController::FContextMenu& Menu = PC.GetContextMenu();
	const ASoldier* Target = Menu.Target.Get();
	if (!Menu.bOpen || !Target || Menu.Items.Num() == 0)
	{
		return;
	}
	const float S = LastScale;
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	UFont* Small = GEngine ? GEngine->GetSmallFont() : Font;
	float MouseX = 0.f, MouseY = 0.f;
	PC.GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);

	const float Width = 250.f * S;
	const float TitleH = 26.f * S;
	const float ItemH = 44.f * S;
	const float Pad = 8.f * S;
	const float Height = TitleH + Menu.Items.Num() * ItemH + Pad;

	// Opens down-right of the cursor, flipped to stay on screen.
	float X = Menu.ScreenPosition.X + 2.f;
	float Y = Menu.ScreenPosition.Y + 2.f;
	if (X + Width > Canvas->ClipX)
	{
		X = FMath::Max(0.f, Menu.ScreenPosition.X - Width - 2.f);
	}
	if (Y + Height > Canvas->ClipY)
	{
		Y = FMath::Max(0.f, Menu.ScreenPosition.Y - Height - 2.f);
	}
	ContextMenuBox = FBox2D(FVector2D(X, Y), FVector2D(X + Width, Y + Height));
	bContextMenuVisible = true;

	DrawGlass(X, Y, Width, Height, PanelColor, true); // GDD §13.4
	DrawRect(TitleColor, X + 1.f, Y + 2.f, Width - 14.f * LastScale, TitleH - 2.f);
	DrawRect(ErrorText, X, Y, 3.f * S, TitleH); // Red accent: this soldier is injured.
	const bool bOwnSquad = PC.GetSquad().Contains(Target);
	const FString Title = bOwnSquad ? FString::Printf(TEXT("SOLDIER %d  -  INJURED"), Target->GetSquadNumber()) : FString(TEXT("ALLY  -  INJURED"));
	float TW = 0.f, TH = 0.f;
	GetTextSize(Title, TW, TH, Small, S);
	DrawText(Title, HeaderText, X + Pad + 2.f * S, Y + (TitleH - TH) * 0.5f, Small, S);

	for (int32 i = 0; i < Menu.Items.Num(); ++i)
	{
		const ASquadPlayerController::FContextMenuItem& Item = Menu.Items[i];
		const FBox2D Box(FVector2D(X + Pad * 0.5f, Y + TitleH + i * ItemH + Pad * 0.5f),
			FVector2D(X + Width - Pad * 0.5f, Y + TitleH + (i + 1) * ItemH));
		ContextItemBoxes.Add(Box);
		const bool bHover = Box.IsInside(Mouse);
		if (Item.bEnabled)
		{
			DrawRect(bHover ? ButtonHover : ButtonColor, Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		}
		else
		{
			DrawRect(ButtonDisabled, Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		}

		// Small medic cross in front of the label.
		const float IconX = Box.Min.X + 8.f * S;
		const float IconY = Box.Min.Y + 7.f * S;
		const FLinearColor CrossColor = Item.bEnabled ? FLinearColor(0.95f, 0.95f, 0.92f) : DimText;
		DrawRect(CrossColor, IconX, IconY, 14.f * S, 14.f * S);
		const FLinearColor CrossRed = Item.bEnabled ? FLinearColor(0.85f, 0.12f, 0.1f) : FLinearColor(0.35f, 0.35f, 0.35f);
		DrawRect(CrossRed, IconX + 5.5f * S, IconY + 2.f * S, 3.f * S, 10.f * S);
		DrawRect(CrossRed, IconX + 2.f * S, IconY + 5.5f * S, 10.f * S, 3.f * S);

		const float TextX = IconX + 22.f * S;
		DrawText(Item.Label, Item.bEnabled ? NormalText : DimText, TextX, Box.Min.Y + 3.f * S, Font, S);
		DrawText(Item.Detail, Item.bEnabled ? DimText : ErrorText, TextX, Box.Min.Y + 23.f * S, Small, 0.9f * S);
	}
}

bool ASquadHUD::IsOverLootMenu(const FVector2D& ScreenPosition) const
{
	return bPanelVisible && PanelBox.IsInside(ScreenPosition);
}

bool ASquadHUD::GetLootActionAt(const FVector2D& ScreenPosition, bool bSingle, FLootAction& OutAction) const
{
	for (const FButton& Button : Buttons)
	{
		if (!Button.bEnabled || !Button.Box.IsInside(ScreenPosition))
		{
			continue;
		}
		OutAction = FLootAction();
		OutAction.Action = Button.Action;
		OutAction.Item = Button.Item;
		OutAction.WeaponIndex = Button.WeaponIndex;
		OutAction.Source = Button.Source.Get();
		OutAction.AmmoFor = Button.AmmoFor.Get();
		OutAction.Count = bSingle ? Button.SingleCount : 0; // 0 = the whole stack.
		const bool bNeedsSource = Button.Action == ELootActionType::Take || Button.Action == ELootActionType::SwapWeapon;
		return !bNeedsSource || OutAction.Source != nullptr;
	}
	return false;
}

void ASquadHUD::DrawLootMenu(ASquadPlayerController& PC)
{
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	ASoldier* Looter = PC.GetSelectedSoldier();
	FString Reason;
	const bool bCanLoot = SquadLoot::CanLoot(Looter, &Reason);

	float MouseX = 0.f, MouseY = 0.f;
	PC.GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);

	auto Header = [](const FString& Text)
	{
		FRow Row;
		Row.Text = Text;
		Row.Color = HeaderText;
		Row.bHeader = true;
		return Row;
	};
	auto Line = [](const FString& Text, const FLinearColor& Color)
	{
		FRow Row;
		Row.Text = Text;
		Row.Color = Color;
		return Row;
	};
	auto WithButton = [bCanLoot](FRow Row, const TCHAR* Label, ELootActionType Action, ELootItemType Item, AActor* Source,
		UWeaponData* AmmoFor, int32 WeaponIndex)
	{
		Row.bHasButton = true;
		Row.Button.Label = Label;
		Row.Button.Action = Action;
		Row.Button.Item = Item;
		Row.Button.Source = Source;
		Row.Button.AmmoFor = AmmoFor;
		Row.Button.WeaponIndex = WeaponIndex;
		Row.Button.SingleCount = Item == ELootItemType::Weapon ? 0 : SquadLoot::GetSingleCount(Item, AmmoFor);
		Row.Button.bEnabled = bCanLoot;
		return Row;
	};
	auto AmmoLine = [](const FLootAmmo& Stack, const UWeaponData* Held)
	{
		const bool bFits = Stack.Weapon == Held;
		return FString::Printf(TEXT("%s rounds   %d%s"), *SquadLoot::WeaponName(Stack.Weapon), Stack.Rounds,
			bFits ? TEXT("") : TEXT("   (other rifle)"));
	};

	TArray<FRow> Left;
	TArray<FRow> Right;
	bool bAnythingToTake = false;

	if (Looter)
	{
		// ---- Left: what the looter carries. Rounds, grenades and medkits can be put down for a squad-mate.
		const FLootInventory& Mine = Looter->GetInventory();
		const UWeaponData* Held = Looter->GetWeaponData();
		Left.Add(Header(TEXT("CARRYING")));
		Left.Add(Line(FString::Printf(TEXT("%s   (%d loaded)"), *SquadLoot::WeaponName(Held), Looter->GetMagazineAmmo()), NormalText));
		for (const FLootAmmo& Stack : Mine.Ammo)
		{
			Left.Add(WithButton(Line(AmmoLine(Stack, Held), Stack.Weapon == Held ? NormalText : DimText),
				TEXT("Drop"), ELootActionType::Drop, ELootItemType::Ammo, nullptr, Stack.Weapon, 0));
		}
		if (Mine.Grenades > 0)
		{
			Left.Add(WithButton(Line(FString::Printf(TEXT("Grenades   %d"), Mine.Grenades), NormalText),
				TEXT("Drop"), ELootActionType::Drop, ELootItemType::Grenade, nullptr, nullptr, 0));
		}
		if (Mine.Medkits > 0)
		{
			Left.Add(WithButton(Line(FString::Printf(TEXT("Medkits   %d"), Mine.Medkits), NormalText),
				TEXT("Drop"), ELootActionType::Drop, ELootItemType::Medkit, nullptr, nullptr, 0));
		}

		// ---- Right: every body and pile on the looter's cell or next to it, in one list.
		const TArray<SquadLoot::FSource> Sources = SquadLoot::GatherSources(Looter);
		if (Sources.Num() == 0)
		{
			Right.Add(Header(TEXT("WITHIN REACH")));
			Right.Add(Line(TEXT("Nothing here."), DimText));
			Right.Add(Line(TEXT("Bodies and dropped items on this cell"), DimText));
			Right.Add(Line(TEXT("or next to it show up here."), DimText));
		}
		for (const SquadLoot::FSource& Source : Sources)
		{
			AActor* Actor = Source.Actor.Get();
			const FLootInventory& Theirs = *Source.Inventory;
			Right.Add(Header(Source.Label + (Source.bOnLooterCell ? TEXT("  (this cell)") : TEXT(""))));
			for (int32 i = 0; i < Theirs.Weapons.Num(); ++i)
			{
				const FLootWeapon& W = Theirs.Weapons[i];
				Right.Add(WithButton(Line(FString::Printf(TEXT("%s   (%d loaded)"), *SquadLoot::WeaponName(W.Weapon), W.LoadedRounds), NormalText),
					TEXT("Swap"), ELootActionType::SwapWeapon, ELootItemType::Weapon, Actor, nullptr, i));
			}
			for (const FLootAmmo& Stack : Theirs.Ammo)
			{
				Right.Add(WithButton(Line(AmmoLine(Stack, Held), Stack.Weapon == Held ? NormalText : DimText),
					TEXT("Take"), ELootActionType::Take, ELootItemType::Ammo, Actor, Stack.Weapon, 0));
				bAnythingToTake = true;
			}
			if (Theirs.Grenades > 0)
			{
				Right.Add(WithButton(Line(FString::Printf(TEXT("Grenades   %d"), Theirs.Grenades), NormalText),
					TEXT("Take"), ELootActionType::Take, ELootItemType::Grenade, Actor, nullptr, 0));
				bAnythingToTake = true;
			}
			if (Theirs.Medkits > 0)
			{
				Right.Add(WithButton(Line(FString::Printf(TEXT("Medkits   %d"), Theirs.Medkits), NormalText),
					TEXT("Take"), ELootActionType::Take, ELootItemType::Medkit, Actor, nullptr, 0));
				bAnythingToTake = true;
			}
			if (Theirs.IsEmpty())
			{
				Right.Add(Line(TEXT("(empty)"), DimText));
			}
		}
	}

	// ---- Panel
	const int32 Rows = FMath::Max3(Left.Num(), Right.Num(), 1);
	const float Height = TitleHeight + Padding + Rows * RowHeight + Padding + FooterHeight;
	const float X = FMath::Max(0.f, (Canvas->ClipX - PanelWidth) * 0.5f);
	// Anchored just above the squad bar so the battlefield in the middle stays visible.
	const float Bottom = bSquadBarVisible ? SquadBarBox.Min.Y - 10.f : Canvas->ClipY - 16.f;
	const float Y = FMath::Max(0.f, Bottom - Height);
	PanelBox = FBox2D(FVector2D(X, Y), FVector2D(X + PanelWidth, Y + Height));
	bPanelVisible = true;

	DrawGlass(X, Y, PanelWidth, Height, PanelColor, true); // GDD §13.4
	DrawRect(TitleColor, X + 1.f, Y + 2.f, PanelWidth - 14.f * LastScale, TitleHeight - 2.f);
	const FString Title = Looter ? FString::Printf(TEXT("LOOT / TRADE  -  SOLDIER %d"), Looter->GetSquadNumber()) : FString(TEXT("LOOT / TRADE"));
	DrawText(Title, HeaderText, X + Padding, Y + 10.f, Font);
	float CloseW = 0.f, CloseH = 0.f;
	const FString CloseHint = TEXT("[Tab] close");
	GetTextSize(CloseHint, CloseW, CloseH, Font);
	DrawText(CloseHint, DimText, X + PanelWidth - Padding - CloseW, Y + 10.f, Font);

	const float BodyY = Y + TitleHeight + Padding;
	if (!Looter)
	{
		DrawText(TEXT("Select a soldier (1-4) to loot or trade with."), NormalText, X + Padding, BodyY, Font);
	}
	DrawColumn(Left, X + Padding, BodyY, ColumnWidth, Mouse, Font);
	DrawColumn(Right, X + PanelWidth - Padding - ColumnWidth, BodyY, ColumnWidth, Mouse, Font);

	// ---- Footer: Take all, why looting is blocked, and how clicks work.
	const float FooterY = Y + Height - FooterHeight;
	if (Looter)
	{
		FButton TakeAll;
		TakeAll.Label = TEXT("Take all");
		TakeAll.Action = ELootActionType::TakeAll;
		TakeAll.bEnabled = bCanLoot && bAnythingToTake;
		TakeAll.Box = FBox2D(FVector2D(X + PanelWidth - Padding - 110.f, FooterY), FVector2D(X + PanelWidth - Padding, FooterY + RowHeight - 2.f));
		DrawButton(TakeAll, Mouse, Font);
	}
	if (Looter && !bCanLoot)
	{
		DrawText(FString::Printf(TEXT("Can't loot: %s"), *Reason), ErrorText, X + Padding, FooterY, Font);
	}
	DrawText(TEXT("Click: whole stack     Shift+click: one (ammo: one clip)     Swap: exchange rifles, loaded rounds included"),
		DimText, X + Padding, FooterY + RowHeight + 6.f, GEngine ? GEngine->GetSmallFont() : Font);
}

void ASquadHUD::DrawColumn(const TArray<FRow>& Rows, float X, float Y, float Width, const FVector2D& Mouse, UFont* Font)
{
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const FRow& Row = Rows[i];
		const float RowY = Y + i * RowHeight;
		DrawText(Row.Text, Row.Color, X + (Row.bHeader ? 0.f : 12.f), RowY + 3.f, Font);
		if (Row.bHasButton)
		{
			FButton Button = Row.Button;
			Button.Box = FBox2D(FVector2D(X + Width - ButtonWidth, RowY + 1.f), FVector2D(X + Width, RowY + RowHeight - 2.f));
			DrawButton(Button, Mouse, Font);
		}
	}
}

void ASquadHUD::DrawButton(FButton Button, const FVector2D& Mouse, UFont* Font)
{
	const FVector2D Size = Button.Box.GetSize();
	const bool bHover = Button.bEnabled && Button.Box.IsInside(Mouse);
	DrawRect(!Button.bEnabled ? ButtonDisabled : (bHover ? ButtonHover : ButtonColor), Button.Box.Min.X, Button.Box.Min.Y, Size.X, Size.Y);

	float TextW = 0.f, TextH = 0.f;
	GetTextSize(Button.Label, TextW, TextH, Font);
	DrawText(Button.Label, Button.bEnabled ? NormalText : DimText,
		Button.Box.Min.X + (Size.X - TextW) * 0.5f, Button.Box.Min.Y + (Size.Y - TextH) * 0.5f, Font);
	Buttons.Add(MoveTemp(Button));
}

// ------------------------------------------------------------------------------------------------ Match status


// ------------------------------------------------------------------------------------------------ Canvas text (GDD §13.4)

namespace
{
	/**
	 * The SquadUI face and size standing in for an engine font at a canvas scale. Canvas text needs a font asset
	 * (the default Slate composite font draws nothing there), so this uses the engine's Roboto font asset.
	 */
	FSlateFontInfo CanvasFontFor(const UFont* Font, float Scale)
	{
		static UFont* Roboto = [] { UFont* F = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")); if (F) { F->AddToRoot(); } return F; }();
		const bool bLarge = Font && GEngine && Font == GEngine->GetLargeFont();
		// Sizes matched by eye to the engine fonts they replace, so canvas layouts keep their metrics.
		const float Size = FMath::Max(4.f, (bLarge ? 11.f : 5.6f) * Scale); // Slate font sizes are floats: no rounding jumps between scales.
		if (!Roboto)
		{
			return FSlateFontInfo(Font ? Font : (GEngine ? GEngine->GetSmallFont() : nullptr), Size);
		}
		// GDD §13.4: the style kit's Rajdhani when its font files are there (scaled up for its small x-height).
		if (UFont* Words = SquadUI::FontAsset(false))
		{
			FSlateFontInfo Styled(Words, Size * 1.22f, (bLarge || Scale >= 1.15f) ? FName("Bold") : FName("SemiBold"));
			Styled.LetterSpacing = bLarge ? 120 : 30;
			return Styled;
		}
		FSlateFontInfo Info(Roboto, Size, (bLarge || Scale >= 1.15f) ? FName("Bold") : FName("Regular"));
		if (bLarge)
		{
			Info.LetterSpacing = 120;
		}
		return Info;
	}
}

void ASquadHUD::DrawText(const FString& Text, FLinearColor TextColor, float ScreenX, float ScreenY, UFont* Font, float Scale, bool bScalePosition)
{
	if (!Canvas || Text.IsEmpty())
	{
		return;
	}
	if (bScalePosition)
	{
		ScreenX *= Scale;
		ScreenY *= Scale;
	}
	FCanvasTextItem Item(FVector2D(ScreenX, ScreenY), FText::FromString(Text), CanvasFontFor(Font, Scale), TextColor);
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.55f * TextColor.A), FVector2D(1.f, 1.f));
	Canvas->DrawItem(Item);
}

void ASquadHUD::GetTextSize(const FString& Text, float& OutWidth, float& OutHeight, UFont* Font, float Scale) const
{
	OutWidth = OutHeight = 0.f;
	if (Text.IsEmpty() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	const FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, CanvasFontFor(Font, Scale));
	OutWidth = Size.X;
	OutHeight = Size.Y;
}

void ASquadHUD::DrawGlass(float X, float Y, float W, float H, const FLinearColor& Fill, bool bAccentTop)
{
	if (!Canvas || W <= 0.f || H <= 0.f)
	{
		return;
	}
	const float C = FMath::Clamp(FMath::FloorToFloat(SquadUI::ChamferFor(H / FMath::Max(LastScale, 0.5f)) * LastScale), 0.f, FMath::Min(W, H) * 0.5f);
	for (int32 I = 0; I < static_cast<int32>(C); ++I)
	{
		DrawRect(Fill, X, Y + I, W - (C - I), 1.f);
		DrawRect(Fill, X + (C - I), Y + H - 1.f - I, W - (C - I), 1.f);
	}
	DrawRect(Fill, X, Y + C, W, H - 2.f * C);
	const FLinearColor E = SquadUI::Edge;
	DrawLine(X, Y, X + W - C, Y, E);
	DrawLine(X + W - C, Y, X + W, Y + C, E);
	DrawLine(X + W, Y + C, X + W, Y + H, E);
	DrawLine(X + W, Y + H, X + C, Y + H, E);
	DrawLine(X + C, Y + H, X, Y + H - C, E);
	DrawLine(X, Y + H - C, X, Y, E);
	if (bAccentTop)
	{
		DrawRect(SquadUI::Accent, X, Y, W - C, 2.f);
	}
}
