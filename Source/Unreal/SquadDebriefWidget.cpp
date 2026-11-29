#include "SquadDebriefWidget.h"

#include "GameFramework/PlayerController.h"

#include "SquadUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"

using namespace SquadUI;

namespace
{
	int32 Idx(ESquadTeam Team) { return Team == ESquadTeam::Axis ? 1 : 0; }

	FString Clock(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}

	float EaseOut(float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return 1.f - FMath::Pow(1.f - T, 3.f);
	}

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, bool bFill = false, const FMargin& Pad = FMargin(0.f),
		EVerticalAlignment VAlign = VAlign_Center, EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UHorizontalBoxSlot* Slot = Box->AddChildToHorizontalBox(Child);
		Slot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		Slot->SetPadding(Pad);
		Slot->SetVerticalAlignment(VAlign);
		Slot->SetHorizontalAlignment(HAlign);
		return Slot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Pad = FMargin(0.f), bool bFill = false,
		EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child);
		Slot->SetPadding(Pad);
		Slot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		Slot->SetHorizontalAlignment(HAlign);
		return Slot;
	}

	UWidget* Fixed(UWidgetTree& Tree, UWidget* Child, float Width)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetContent(Child);
		return Box;
	}

	/** A small tag in a framed box, e.g. "CO", "YOUR TEAM", "BOT". */
	UWidget* Tag(UWidgetTree& Tree, const FString& Str, const FLinearColor& Color)
	{
		return MakePanel(Tree, MakeText(Tree, Str, EFont::Label, 9, Color, ETextJustify::Center), FMargin(6.f, 1.f),
			FLinearColor(0.f, 0.f, 0.f, 0.35f), Color * FLinearColor(1.f, 1.f, 1.f, 0.7f));
	}
}

// ==================================================================== Graph

void USquadScoreGraph::SetData(const FMatchDebrief& InDebrief, ESquadTeam InLocalTeam)
{
	Debrief = InDebrief;
	LocalTeam = InLocalTeam;
	RevealStart = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCurrentTime() : 0.0;
	WhiteBrush = FSlateBrush();
	WhiteBrush.TintColor = FSlateColor(FLinearColor::White);
}

float USquadScoreGraph::ScoreAt(int32 TeamIndex, float Time) const
{
	const TArray<FMatchTimelineSample>& T = Debrief.Timeline;
	if (T.IsEmpty())
	{
		return 0.f;
	}
	if (Time <= T[0].Time)
	{
		return T[0].Score[TeamIndex];
	}
	for (int32 I = 1; I < T.Num(); ++I)
	{
		if (Time <= T[I].Time)
		{
			const float Span = FMath::Max(T[I].Time - T[I - 1].Time, KINDA_SMALL_NUMBER);
			return FMath::Lerp(T[I - 1].Score[TeamIndex], T[I].Score[TeamIndex], (Time - T[I - 1].Time) / Span);
		}
	}
	return T.Last().Score[TeamIndex];
}

int32 USquadScoreGraph::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, Geo, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const FVector2f Size = FVector2f(Geo.GetLocalSize());
	if (Size.X < 50.f || Size.Y < 50.f || Debrief.Timeline.IsEmpty())
	{
		return LayerId;
	}

	const float Left = 44.f, Right = 12.f, Top = 10.f;
	const float StripH = 14.f, StripGap = 10.f, AxisH = 22.f;
	const float PlotW = Size.X - Left - Right;
	const float PlotH = Size.Y - Top - StripH - StripGap - AxisH;
	const float PlotBottom = Top + PlotH;
	const float Duration = FMath::Max(Debrief.Duration, 1.f);

	float MaxScore = 10.f;
	for (const FMatchTimelineSample& S : Debrief.Timeline)
	{
		MaxScore = FMath::Max3(MaxScore, S.Score[0], S.Score[1]);
	}
	// Round the scale up to a tidy step.
	const float Step = MaxScore <= 20.f ? 5.f : MaxScore <= 50.f ? 10.f : MaxScore <= 120.f ? 20.f : 50.f;
	MaxScore = FMath::CeilToFloat(MaxScore / Step) * Step;

	auto ToX = [&](float Time) { return Left + PlotW * FMath::Clamp(Time / Duration, 0.f, 1.f); };
	auto ToY = [&](float Score) { return PlotBottom - PlotH * FMath::Clamp(Score / MaxScore, 0.f, 1.f); };
	auto Box = [&](int32 Layer, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
			&WhiteBrush, ESlateDrawEffect::None, Color);
	};
	auto Text = [&](int32 Layer, const FString& Str, float X, float Y, const FLinearColor& Color, int32 FontSize = 9)
	{
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(200.f, 20.f), FSlateLayoutTransform(FVector2f(X, Y))),
			Str, Font(EFont::Label, FontSize), ESlateDrawEffect::None, Color);
	};

	const int32 GridLayer = LayerId + 1;
	const int32 LineLayer = LayerId + 2;
	const int32 MarkLayer = LayerId + 3;

	// ---- Grid and axes.
	for (float V = 0.f; V <= MaxScore + 0.1f; V += Step)
	{
		const float Y = ToY(V);
		Box(GridLayer, Left, Y, PlotW, 1.f, FLinearColor(1.f, 1.f, 1.f, V == 0.f ? 0.22f : 0.06f));
		Text(GridLayer, FString::FromInt(FMath::RoundToInt(V)), 4.f, Y - 7.f, TextFaint);
	}
	const float Minutes = Duration / 60.f;
	const float TickMinutes = Minutes <= 6.f ? 1.f : Minutes <= 15.f ? 2.f : 5.f;
	for (float M = 0.f; M <= Minutes + 0.01f; M += TickMinutes)
	{
		const float X = ToX(M * 60.f);
		Box(GridLayer, X, Top, 1.f, PlotH, FLinearColor(1.f, 1.f, 1.f, 0.04f));
		Text(GridLayer, FString::Printf(TEXT("%d:00"), FMath::RoundToInt(M)), X - 10.f, Size.Y - AxisH + 6.f, TextFaint);
	}

	// ---- Reveal: the lines draw from left to right over 1.6 s.
	const double Now = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCurrentTime() : RevealStart + 10.0;
	const float Reveal = EaseOut(static_cast<float>((Now - RevealStart) / 1.6));
	const float RevealTime = Duration * Reveal;

	// ---- VP control strip: for each sample span, how the VPs were split (Allies | neutral | Axis).
	const int32 NumVPs = FMath::Max(1, Debrief.VPs.Num());
	const float StripY = PlotBottom + StripGap;
	Box(GridLayer, Left, StripY, PlotW, StripH, FLinearColor(1.f, 1.f, 1.f, 0.04f));
	if (!Debrief.VPs.IsEmpty())
	{
		for (int32 I = 0; I + 1 < Debrief.Timeline.Num(); ++I)
		{
			const FMatchTimelineSample& A = Debrief.Timeline[I];
			const float T0 = A.Time, T1 = FMath::Min(Debrief.Timeline[I + 1].Time, RevealTime);
			if (T1 <= T0)
			{
				break;
			}
			const float X0 = ToX(T0), W = ToX(T1) - X0;
			const float AlliedH = StripH * A.VPsOwned[0] / NumVPs;
			const float AxisH2 = StripH * A.VPsOwned[1] / NumVPs;
			Box(LineLayer, X0, StripY, W, AlliedH, TeamColor(ESquadTeam::Allies) * FLinearColor(1.f, 1.f, 1.f, 0.75f));
			Box(LineLayer, X0, StripY + StripH - AxisH2, W, AxisH2, TeamColor(ESquadTeam::Axis) * FLinearColor(1.f, 1.f, 1.f, 0.75f));
		}
	}
	Text(GridLayer, TEXT("VP"), 4.f, StripY, TextFaint, 8);

	// ---- Score lines, the local team's drawn last (on top) and brighter.
	for (const ESquadTeam Team : { LocalTeam == ESquadTeam::Allies ? ESquadTeam::Axis : ESquadTeam::Allies, LocalTeam })
	{
		const int32 T = Idx(Team);
		TArray<FVector2f> Points;
		for (const FMatchTimelineSample& S : Debrief.Timeline)
		{
			if (S.Time > RevealTime)
			{
				Points.Add(FVector2f(ToX(RevealTime), ToY(ScoreAt(T, RevealTime))));
				break;
			}
			Points.Add(FVector2f(ToX(S.Time), ToY(S.Score[T])));
		}
		if (Points.Num() < 2)
		{
			continue;
		}
		const FLinearColor Color = Team == LocalTeam ? TeamText(Team) : TeamColor(Team);
		FSlateDrawElement::MakeLines(Out, LineLayer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None,
			Color * FLinearColor(1.f, 1.f, 1.f, 0.16f), true, 8.f); // Glow.
		FSlateDrawElement::MakeLines(Out, LineLayer, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, 2.5f);
		const FVector2f End = Points.Last();
		Box(MarkLayer, End.X - 3.f, End.Y - 3.f, 6.f, 6.f, Color);
	}

	// ---- Events: kills as small squares on the scoring team's line, captures as brass-edged markers with the VP's letter.
	for (const FMatchTimelineEvent& E : Debrief.Events)
	{
		if (E.Time > RevealTime)
		{
			continue;
		}
		const float X = ToX(E.Time);
		const float Y = ToY(ScoreAt(Idx(E.Team), E.Time));
		if (E.Type == EMatchEventType::Capture)
		{
			Box(MarkLayer, X - 6.f, Y - 6.f, 12.f, 12.f, Accent);
			Box(MarkLayer + 1, X - 4.f, Y - 4.f, 8.f, 8.f, TeamColor(E.Team));
			FString Letter = E.Label;
			Letter.RemoveFromStart(TEXT("VP "));
			Text(MarkLayer + 1, Letter, X - 4.f, Y - 22.f, Accent, 9);
		}
		else
		{
			const FLinearColor Color = E.Type == EMatchEventType::TeamKill ? TextLo : TeamText(E.Team);
			Box(MarkLayer, X - 2.5f, Y - 2.5f, 5.f, 5.f, Color);
			Box(MarkLayer, X - 0.5f, PlotBottom - 6.f, 1.f, 6.f, Color * FLinearColor(1.f, 1.f, 1.f, 0.6f)); // Tick on the axis.
		}
	}
	return MarkLayer + 2;
}

// ==================================================================== Debrief

void USquadDebriefWidget::Init(const ASquadGameState& GameState, ESquadTeam InLocalTeam, int32 InLocalSquadId)
{
	Debrief = GameState.GetDebrief();
	LocalTeam = InLocalTeam;
	LocalSquadId = InLocalSquadId;
	WinningTeam = GameState.GetWinningTeam();
	VictoryReason = GameState.GetVictoryReason();
	bDraw = GameState.IsDraw();
	ReceivedTime = GameState.GetDebriefReceivedTime();
	for (const ESquadTeam Team : { ESquadTeam::Allies, ESquadTeam::Axis })
	{
		KillPoints[Idx(Team)] = GameState.GetKillPoints(Team);
		VPPoints[Idx(Team)] = GameState.GetVPPoints(Team);
		FinalScore[Idx(Team)] = GameState.GetScore(Team);
	}
}

TSharedRef<SWidget> USquadDebriefWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void USquadDebriefWidget::BuildTree()
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Root = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Root;

	// ---- Backdrop: darkens the battlefield, a little heavier at the top and bottom.
	{
		UBorder* Dim = Tree.ConstructWidget<UBorder>();
		FSlateBrush Brush;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		Dim->SetBrush(Brush);
		Dim->SetBrushColor(Ink * FLinearColor(1.f, 1.f, 1.f, 0.86f));
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Dim);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
		Backdrop = Dim;
	}

	// ---- The report, centred, at most 1560 wide.
	{
		USizeBox* Width = Tree.ConstructWidget<USizeBox>();
		Width->SetMaxDesiredWidth(1560.f);
		UVerticalBox* Body = Tree.ConstructWidget<UVerticalBox>();
		Width->SetContent(Body);

		AddV(Body, BuildHeader(), FMargin(0.f, 0.f, 0.f, 18.f));

		UHorizontalBox* Scores = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Scores, BuildScoreCard(ESquadTeam::Allies), true, FMargin(0.f), VAlign_Fill);
		{
			UVerticalBox* Mid = Tree.ConstructWidget<UVerticalBox>();
			AddV(Mid, MakeText(Tree, TEXT("VS"), EFont::Display, 22, TextFaint, ETextJustify::Center), FMargin(0.f, 30.f, 0.f, 6.f), false, HAlign_Center);
			AddV(Mid, MakeText(Tree, Clock(Debrief.Duration), EFont::Numeric, 16, TextLo, ETextJustify::Center), FMargin(0.f), false, HAlign_Center);
			AddV(Mid, MakeText(Tree, TEXT("MATCH TIME"), EFont::Label, 8, TextFaint, ETextJustify::Center), FMargin(0.f, 2.f), false, HAlign_Center);
			AddH(Scores, Fixed(Tree, Mid, 120.f), false, FMargin(0.f), VAlign_Top);
		}
		AddH(Scores, BuildScoreCard(ESquadTeam::Axis), true, FMargin(0.f), VAlign_Fill);
		AddV(Body, Scores, FMargin(0.f, 0.f, 0.f, 16.f));

		AddV(Body, BuildGraphPanel(), FMargin(0.f, 0.f, 0.f, 16.f));

		UHorizontalBox* Tables = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Tables, BuildSquadTable(ESquadTeam::Allies), true, FMargin(0.f, 0.f, 8.f, 0.f), VAlign_Top);
		AddH(Tables, BuildSquadTable(ESquadTeam::Axis), true, FMargin(8.f, 0.f, 0.f, 0.f), VAlign_Top);
		AddV(Body, Tables);

		UOverlaySlot* OSlot = Root->AddChildToOverlay(Width);
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Top);
		OSlot->SetPadding(FMargin(48.f, 34.f, 48.f, 70.f));
		ReportBody = Width;
	}

	// ---- Footer: restart countdown and the hide / show button. Stays when the report is hidden.
	{
		UHorizontalBox* Footer = Tree.ConstructWidget<UHorizontalBox>();
		UHorizontalBox* Left = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Left, MakeBar(Tree, Good, 4.f, 16.f), false, FMargin(0.f, 0.f, 10.f, 0.f));
		FooterText = MakeText(Tree, TEXT(""), EFont::Label, 11, TextLo);
		AddH(Left, FooterText);
		AddH(Footer, MakePanel(Tree, Left, FMargin(14.f, 8.f)), false);
		AddH(Footer, Tree.ConstructWidget<USpacer>(), true);
		UTextBlock* Label = nullptr;
		UButton* Toggle = MakeButton(Tree, TEXT("Hide report"), &Label);
		ToggleLabel = Label;
		Toggle->OnClicked.AddDynamic(this, &USquadDebriefWidget::OnToggleReport);
		AddH(Footer, Toggle);
		UButton* Lobby = MakeButton(Tree, TEXT("Return to lobby"), nullptr, true);
		Lobby->OnClicked.AddDynamic(this, &USquadDebriefWidget::OnReturnToLobby);
		AddH(Footer, Lobby, false, FMargin(12.f, 0.f, 0.f, 0.f));

		UOverlaySlot* OSlot = Root->AddChildToOverlay(Footer);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Bottom);
		OSlot->SetPadding(FMargin(48.f, 0.f, 48.f, 22.f));
	}
}

UWidget* USquadDebriefWidget::BuildHeader()
{
	UWidgetTree& Tree = *WidgetTree;
	const bool bWon = !bDraw && WinningTeam == LocalTeam;
	const FString Title = bDraw ? TEXT("DRAW") : bWon ? TEXT("VICTORY") : TEXT("DEFEAT");
	const FLinearColor TitleColor = bDraw ? TextHi : bWon ? Accent : Danger;
	const int32 A = FinalScore[0], X = FinalScore[1];
	const TCHAR* Winner = TeamName(WinningTeam);
	FString Reason;
	switch (VictoryReason)
	{
	case EVictoryReason::Draw:         Reason = TEXT("Both sides wiped out"); break;
	case EVictoryReason::TimeDraw:     Reason = FString::Printf(TEXT("Time expired - points level at %d : %d"), A, X); break;
	case EVictoryReason::Annihilation: Reason = FString::Printf(TEXT("%s win - enemy force annihilated"), Winner); break;
	case EVictoryReason::Points:       Reason = FString::Printf(TEXT("Time expired - %s win on points %d : %d"), Winner, FMath::Max(A, X), FMath::Min(A, X)); break;
	default:                           Reason = FString::Printf(TEXT("%s win - held every Victory Point"), Winner); break;
	}

	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	{
		UHorizontalBox* Kicker = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Kicker, MakeBar(Tree, Edge, 60.f, 1.f), false, FMargin(0.f, 0.f, 12.f, 0.f));
		AddH(Kicker, MakeText(Tree, TEXT("AFTER-ACTION REPORT"), EFont::Label, 11, TextFaint));
		AddH(Kicker, MakeBar(Tree, Edge, 60.f, 1.f), false, FMargin(12.f, 0.f, 0.f, 0.f));
		AddV(Box, Kicker, FMargin(0.f), false, HAlign_Center);
	}
	AddV(Box, MakeText(Tree, Title, EFont::Display, 64, TitleColor, ETextJustify::Center), FMargin(0.f, 2.f, 0.f, 0.f), false, HAlign_Center);
	AddV(Box, MakeText(Tree, Reason.ToUpper(), EFont::Heading, 17, TextHi, ETextJustify::Center), FMargin(0.f, 0.f, 0.f, 4.f), false, HAlign_Center);
	const FString Meta = FString::Printf(TEXT("%s   |   %s   |   PLAYING %s"), *Debrief.MapName.ToUpper(), *Clock(Debrief.Duration), TeamName(LocalTeam));
	AddV(Box, MakeText(Tree, Meta, EFont::Label, 10, TextFaint, ETextJustify::Center), FMargin(0.f), false, HAlign_Center);
	AddV(Box, MakeBar(Tree, TitleColor * FLinearColor(1.f, 1.f, 1.f, 0.7f), 220.f, 2.f), FMargin(0.f, 12.f, 0.f, 0.f), false, HAlign_Center);
	return Box;
}

UWidget* USquadDebriefWidget::BuildScoreCard(ESquadTeam Team)
{
	UWidgetTree& Tree = *WidgetTree;
	const int32 T = Idx(Team);
	const bool bMine = Team == LocalTeam;
	const bool bRight = Team == ESquadTeam::Axis;

	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	{
		UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Head, MakeText(Tree, TeamName(Team), EFont::Heading, 20, TeamText(Team)));
		if (bMine)
		{
			AddH(Head, Tag(Tree, TEXT("YOUR TEAM"), Accent), false, FMargin(10.f, 0.f, 0.f, 0.f));
		}
		if (!bDraw && WinningTeam == Team)
		{
			AddH(Head, Tag(Tree, TEXT("WINNER"), TextHi), false, FMargin(8.f, 0.f, 0.f, 0.f));
		}
		AddV(Content, Head, FMargin(0.f), false, bRight ? HAlign_Right : HAlign_Left);
	}
	UTextBlock* Score = MakeText(Tree, TEXT("0"), EFont::Display, 54, bMine ? TextHi : TextLo, bRight ? ETextJustify::Right : ETextJustify::Left);
	(Team == ESquadTeam::Allies ? AlliedScoreText : AxisScoreText) = Score;
	AddV(Content, Score, FMargin(0.f, -4.f, 0.f, 4.f), false, bRight ? HAlign_Right : HAlign_Left);

	// Points by source (GDD §11.3).
	auto Line = [&](const FString& Label, const FString& Detail, const FString& Value)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, MakeText(Tree, Label, EFont::Label, 10, TextLo));
		AddH(Row, MakeText(Tree, Detail, EFont::Body, 11, TextFaint), true, FMargin(10.f, 0.f));
		AddH(Row, MakeText(Tree, Value, EFont::Numeric, 15, TextHi, ETextJustify::Right));
		AddV(Content, Row, FMargin(0.f, 2.f));
	};
	AddV(Content, MakeBar(Tree, Edge, 0.f, 1.f), FMargin(0.f, 2.f, 0.f, 4.f));
	const int32 EnemyLosses = [&]
	{
		int32 N = 0;
		for (const FSquadDebriefRecord& R : Debrief.Squads)
		{
			N += R.Team != Team ? R.Losses : 0;
		}
		return N;
	}();
	Line(TEXT("KILL POINTS"), FString::Printf(TEXT("%d enemy dead x %d"), EnemyLosses, Debrief.PointsPerKill),
		FString::FromInt(FMath::RoundToInt(KillPoints[T])));
	for (const FVPDebriefRecord& VP : Debrief.VPs)
	{
		Line(FString::Printf(TEXT("VP %s"), *VP.Name.ToUpper()),
			FString::Printf(TEXT("held %s, taken %dx"), *Clock(VP.OwnedSeconds[T]), VP.Captures[T]),
			FString::Printf(TEXT("%.1f"), VP.Points[T]));
	}
	if (Debrief.VPs.IsEmpty())
	{
		Line(TEXT("VP POINTS"), TEXT(""), FString::FromInt(FMath::FloorToInt(VPPoints[T])));
	}

	UHorizontalBox* Card = Tree.ConstructWidget<UHorizontalBox>();
	UWidget* Stripe = MakeBar(Tree, TeamColor(Team), 4.f, 1.f);
	if (!bRight)
	{
		AddH(Card, Stripe, false, FMargin(0.f), VAlign_Fill);
	}
	AddH(Card, MakePanel(Tree, Content, FMargin(18.f, 12.f), PanelFill, bMine ? Accent * FLinearColor(1.f, 1.f, 1.f, 0.5f) : Edge, bMine), true, FMargin(0.f), VAlign_Fill);
	if (bRight)
	{
		AddH(Card, Stripe, false, FMargin(0.f), VAlign_Fill);
	}
	return Card;
}

UWidget* USquadDebriefWidget::BuildGraphPanel()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	{
		UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Head, MakeSectionHeader(Tree, TEXT("Match progression")), true);
		auto Key = [&](const FLinearColor& Color, float W, float H, const FString& Label)
		{
			AddH(Head, MakeBar(Tree, Color, W, H), false, FMargin(18.f, 0.f, 6.f, 0.f));
			AddH(Head, MakeText(Tree, Label, EFont::Label, 9, TextLo));
		};
		Key(TeamColor(ESquadTeam::Allies), 16.f, 3.f, TEXT("ALLIES"));
		Key(TeamColor(ESquadTeam::Axis), 16.f, 3.f, TEXT("AXIS"));
		Key(TextHi, 5.f, 5.f, TEXT("KILL"));
		Key(Accent, 9.f, 9.f, TEXT("VP CAPTURE"));
		Key(TextFaint, 16.f, 9.f, TEXT("VP CONTROL"));
		AddV(Content, Head, FMargin(0.f, 0.f, 0.f, 8.f));
	}
	USquadScoreGraph* Graph = Tree.ConstructWidget<USquadScoreGraph>(USquadScoreGraph::StaticClass());
	Graph->SetData(Debrief, LocalTeam);
	USizeBox* Height = Tree.ConstructWidget<USizeBox>();
	Height->SetHeightOverride(230.f);
	Height->SetContent(Graph);
	AddV(Content, Height);
	return MakePanel(Tree, Content, FMargin(18.f, 12.f, 18.f, 8.f), PanelFill, Edge, true);
}

UWidget* USquadDebriefWidget::BuildSquadRow(const FSquadDebriefRecord* R, bool bHeader)
{
	UWidgetTree& Tree = *WidgetTree;
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	const bool bMine = R && R->Team == LocalTeam && R->SquadId == LocalSquadId;

	// Who: role, rank, name.
	{
		UHorizontalBox* Who = Tree.ConstructWidget<UHorizontalBox>();
		if (bHeader)
		{
			AddH(Who, MakeText(Tree, TEXT("SQUAD"), EFont::Label, 9, TextFaint));
		}
		else
		{
			AddH(Who, MakeBar(Tree, bMine ? Accent : FLinearColor(0.f, 0.f, 0.f, 0.f), 3.f, 18.f), false, FMargin(0.f, 0.f, 8.f, 0.f));
			if (!R->Role.IsEmpty())
			{
				AddH(Who, Tag(Tree, R->Role, Accent), false, FMargin(0.f, 0.f, 6.f, 0.f));
			}
			if (R->bBot)
			{
				AddH(Who, Tag(Tree, TEXT("BOT"), TextFaint), false, FMargin(0.f, 0.f, 6.f, 0.f));
			}
			else if (!R->Rank.IsEmpty())
			{
				AddH(Who, MakeText(Tree, R->Rank, EFont::Label, 9, TextLo), false, FMargin(0.f, 0.f, 6.f, 0.f));
			}
			FString Name = R->Name;
			if (!R->Regiment.IsEmpty())
			{
				Name = FString::Printf(TEXT("[%s] %s"), *R->Regiment, *Name);
			}
			AddH(Who, MakeText(Tree, Name, EFont::Body, 13, bMine ? TextHi : FMath::Lerp(TextLo, TextHi, 0.5f)));
		}
		AddH(Row, Who, true);
	}

	auto Cell = [&](const FString& Str, const FLinearColor& Color, float Width)
	{
		AddH(Row, Fixed(Tree, MakeText(Tree, Str, bHeader ? EFont::Label : EFont::Numeric, bHeader ? 9 : 15, Color, ETextJustify::Center), Width));
	};
	if (bHeader)
	{
		Cell(TEXT("K"), TextFaint, 48.f);
		Cell(TEXT("TK"), TextFaint, 48.f);
		Cell(TEXT("LOST"), TextFaint, 56.f);
		Cell(TEXT("CAP"), TextFaint, 48.f);
		Cell(TEXT("PTS"), TextFaint, 56.f);
		Cell(TEXT("ELO"), TextFaint, 86.f);
	}
	else
	{
		Cell(FString::FromInt(R->Kills), TextHi, 48.f);
		Cell(FString::FromInt(R->TeamKills), R->TeamKills > 0 ? Danger : TextFaint, 48.f);
		Cell(FString::FromInt(R->Losses), R->Losses > 0 ? TextLo : TextFaint, 56.f);
		Cell(FString::FromInt(R->Captures), R->Captures > 0 ? TextHi : TextFaint, 48.f);
		Cell(FString::FromInt(R->KillPoints), Accent, 56.f);
		if (R->bBot)
		{
			Cell(TEXT("-"), TextFaint, 86.f);
		}
		else if (R->bEloKnown)
		{
			Cell(FString::Printf(TEXT("%+d"), R->EloChange), R->EloChange >= 0 ? Good : Danger, 86.f);
		}
		else
		{
			// GDD §14.4: the post-match ELO service doesn't exist yet.
			AddH(Row, Fixed(Tree, MakeText(Tree, TEXT("PENDING"), EFont::Label, 8, TextFaint, ETextJustify::Center), 86.f));
		}
	}
	return MakePanel(Tree, Row, FMargin(8.f, bHeader ? 2.f : 5.f), bHeader ? FLinearColor(0.f, 0.f, 0.f, 0.f) : (bMine ? PanelRaised : FLinearColor(1.f, 1.f, 1.f, 0.02f)),
		bHeader ? FLinearColor(0.f, 0.f, 0.f, 0.f) : (bMine ? Accent * FLinearColor(1.f, 1.f, 1.f, 0.45f) : FLinearColor(0.f, 0.f, 0.f, 0.f)));
}

UWidget* USquadDebriefWidget::BuildSquadTable(ESquadTeam Team)
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	AddV(Content, MakeSectionHeader(Tree, FString::Printf(TEXT("%s squads"), TeamName(Team))), FMargin(0.f, 0.f, 0.f, 6.f));
	AddV(Content, BuildSquadRow(nullptr, true));
	for (const FSquadDebriefRecord& R : Debrief.Squads)
	{
		if (R.Team == Team)
		{
			AddV(Content, BuildSquadRow(&R, false), FMargin(0.f, 2.f));
		}
	}
	return MakePanel(Tree, Content, FMargin(16.f, 12.f));
}

void USquadDebriefWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Age += InDeltaTime;

	// Scores count up after the report appears.
	const float Count = EaseOut((Age - 0.3f) / 1.3f);
	if (AlliedScoreText)
	{
		AlliedScoreText->SetText(FText::AsNumber(FMath::RoundToInt(FinalScore[0] * Count)));
	}
	if (AxisScoreText)
	{
		AxisScoreText->SetText(FText::AsNumber(FMath::RoundToInt(FinalScore[1] * Count)));
	}

	if (FooterText)
	{
		const UWorld* World = GetWorld();
		const float Left = Debrief.RestartDelay - ((World ? World->GetRealTimeSeconds() : 0.f) - ReceivedTime);
		FooterText->SetText(FText::FromString(Debrief.RestartDelay > 0.f
			? FString::Printf(TEXT("NEXT MATCH IN %s"), *Clock(FMath::CeilToFloat(FMath::Max(0.f, Left))))
			: FString(TEXT("MATCH OVER - AWAITING NEXT DEPLOYMENT"))));
	}
}

void USquadDebriefWidget::OnReturnToLobby()
{
	// GDD §3.4.1: leave the server for the main menu (the default map).
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->ClientTravel(TEXT("/Game/Maps/MainMenu"), TRAVEL_Absolute);
	}
}

void USquadDebriefWidget::OnToggleReport()
{
	bReportHidden = !bReportHidden;
	const ESlateVisibility Vis = bReportHidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible;
	if (ReportBody)
	{
		ReportBody->SetVisibility(Vis);
	}
	if (Backdrop)
	{
		Backdrop->SetVisibility(bReportHidden ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (ToggleLabel)
	{
		ToggleLabel->SetText(FText::FromString(bReportHidden ? TEXT("SHOW REPORT") : TEXT("HIDE REPORT")));
	}
}
