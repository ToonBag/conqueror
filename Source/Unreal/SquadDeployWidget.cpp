#include "SquadDeployWidget.h"

#include "LootSystem.h"
#include "Soldier.h"
#include "SquadGameState.h"
#include "SquadPlayerController.h"
#include "SquadPlayerState.h"
#include "SquadUIStyle.h"
#include "TacticalPlan.h"
#include "WeaponData.h"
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
#include "EngineUtils.h"

using namespace SquadUI;

namespace
{
	constexpr ESupplyItem AllItems[] = { ESupplyItem::MachineGun, ESupplyItem::SubmachineGun, ESupplyItem::AmmoPack,
		ESupplyItem::Grenade, ESupplyItem::Medkit, ESupplyItem::C4 };

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, bool bFill = false, const FMargin& Pad = FMargin(0.f),
		EVerticalAlignment VAlign = VAlign_Center)
	{
		UHorizontalBoxSlot* HSlot = Box->AddChildToHorizontalBox(Child);
		HSlot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		HSlot->SetPadding(Pad);
		HSlot->SetVerticalAlignment(VAlign);
		return HSlot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Pad = FMargin(0.f), EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* VSlot = Box->AddChildToVerticalBox(Child);
		VSlot->SetPadding(Pad);
		VSlot->SetHorizontalAlignment(HAlign);
		return VSlot;
	}

	UWidget* Fixed(UWidgetTree& Tree, UWidget* Child, float Width)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetContent(Child);
		return Box;
	}

	FString Clock(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}

	TArray<ASoldier*> OwnSoldiers(const ASquadPlayerController& PC)
	{
		TArray<ASoldier*> Out;
		for (TActorIterator<ASoldier> It(PC.GetWorld()); It; ++It)
		{
			if (PC.IsOwnSquad(*It))
			{
				Out.Add(*It);
			}
		}
		Out.Sort([](const ASoldier& A, const ASoldier& B) { return A.GetSquadNumber() < B.GetSquadNumber(); });
		return Out;
	}
}

TSharedRef<SWidget> USquadDeployWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UWidget* USquadDeployWidget::SolidPanel(UWidget* Child, const FMargin& InPadding)
{
	UWidget* Panel = MakePanel(*WidgetTree, Child, InPadding, PanelFill, Edge, true, true); // Accent line; swallows clicks.
	return Panel;
}

UButton* USquadDeployWidget::SmallButton(const FString& Label, TFunction<void()> Fn, bool bEnabled)
{
	UWidgetTree& Tree = *WidgetTree;
	UButton* Button = Tree.ConstructWidget<UButton>();
	FButtonStyle Style;
	Style.SetNormal(PanelBrush(PanelRaised, Edge));
	Style.SetHovered(PanelBrush(PanelRaised, Accent));
	Style.SetPressed(PanelBrush(Ink, Accent));
	Style.SetDisabled(PanelBrush(FLinearColor(0.f, 0.f, 0.f, 0.2f), FLinearColor(1.f, 1.f, 1.f, 0.06f)));
	Style.SetNormalPadding(FMargin(6.f, 1.f));
	Style.SetPressedPadding(FMargin(6.f, 2.f, 6.f, 0.f));
	Button->SetStyle(Style);
	Button->SetContent(MakeText(Tree, Label, EFont::Label, 9, bEnabled ? TextHi : TextFaint, ETextJustify::Center));
	Button->SetIsEnabled(bEnabled);
	USquadUIAction* Action = NewObject<USquadUIAction>(this);
	Action->Fn = MoveTemp(Fn);
	Actions.Add(Action);
	Button->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
	return Button;
}

void USquadDeployWidget::BuildTree()
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Root = Tree.ConstructWidget<UOverlay>();
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Tree.RootWidget = Root;

	// ---- Banner, top centre.
	{
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		{
			UVerticalBox* Title = Tree.ConstructWidget<UVerticalBox>();
			AddV(Title, MakeText(Tree, TEXT("PRE-DEPLOYMENT"), EFont::Label, 10, Accent));
			TimerText = MakeText(Tree, TEXT("0:00"), EFont::Display, 28, TextHi);
			AddV(Title, TimerText, FMargin(0.f, -2.f, 0.f, 0.f));
			AddH(Row, Title);
		}
		AddH(Row, MakeBar(Tree, Edge, 1.f, 40.f), false, FMargin(18.f, 0.f));
		{
			UVerticalBox* Ready = Tree.ConstructWidget<UVerticalBox>();
			AlliedReadyText = MakeText(Tree, TEXT(""), EFont::Label, 10, TeamText(ESquadTeam::Allies));
			AxisReadyText = MakeText(Tree, TEXT(""), EFont::Label, 10, TeamText(ESquadTeam::Axis));
			AddV(Ready, AlliedReadyText, FMargin(0.f, 2.f));
			AddV(Ready, AxisReadyText, FMargin(0.f, 2.f));
			AddH(Row, Ready);
		}
		{
			UTextBlock* Label = nullptr;
			UButton* Button = MakeButton(Tree, TEXT("Ready"), &Label, true);
			ReadyLabel = Label;
			Button->OnClicked.AddDynamic(this, &USquadDeployWidget::OnReadyClicked);
			AddH(Row, Button, false, FMargin(22.f, 0.f, 0.f, 0.f));
		}
		AddV(Column, SolidPanel(Row, FMargin(20.f, 10.f)), FMargin(0.f), HAlign_Center);
		HintText = MakeText(Tree, TEXT(""), EFont::Label, 10, TextLo, ETextJustify::Center);
		AddV(Column, MakePanel(Tree, HintText, FMargin(12.f, 3.f)), FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center); // On glass: readable over any ground.

		UOverlaySlot* OSlot = Root->AddChildToOverlay(Column);
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Top);
		OSlot->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
		Column->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	// ---- Last seconds: a big central countdown.
	{
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		AddV(Box, MakeText(Tree, TEXT("DEPLOYING IN"), EFont::Heading, 22, Accent, ETextJustify::Center), FMargin(0.f), HAlign_Center);
		CountdownText = MakeText(Tree, TEXT(""), EFont::Display, 96, TextHi, ETextJustify::Center);
		AddV(Box, CountdownText, FMargin(0.f), HAlign_Center);
		Box->SetVisibility(ESlateVisibility::Collapsed);
		CountdownBox = Box;
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Box);
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Center);
	}

	// ---- SUPPLY, left.
	{
		UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
		AddV(Content, MakeSectionHeader(Tree, TEXT("Supply")), FMargin(0.f, 0.f, 0.f, 8.f));
		SupplyList = Tree.ConstructWidget<UVerticalBox>();
		AddV(Content, SupplyList);
		USizeBox* Width = Tree.ConstructWidget<USizeBox>();
		Width->SetWidthOverride(350.f);
		Width->SetContent(SolidPanel(Content, FMargin(14.f, 12.f)));
		SupplyPanel = Width;
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Width);
		OSlot->SetHorizontalAlignment(HAlign_Left);
		OSlot->SetVerticalAlignment(VAlign_Top);
		OSlot->SetPadding(FMargin(16.f, 110.f, 0.f, 0.f));
	}

	// ---- LOADOUT, right.
	{
		UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
		AddV(Content, MakeSectionHeader(Tree, TEXT("Loadout")), FMargin(0.f, 0.f, 0.f, 8.f));
		LoadoutList = Tree.ConstructWidget<UVerticalBox>();
		AddV(Content, LoadoutList);
		AddV(Content, MakeText(Tree, TEXT("TAB  HIDE / SHOW"), EFont::Label, 8, TextFaint), FMargin(0.f, 8.f, 0.f, 0.f), HAlign_Right);
		USizeBox* Width = Tree.ConstructWidget<USizeBox>();
		Width->SetWidthOverride(380.f);
		Width->SetContent(SolidPanel(Content, FMargin(14.f, 12.f)));
		LoadoutPanel = Width;
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Width);
		OSlot->SetHorizontalAlignment(HAlign_Right);
		OSlot->SetVerticalAlignment(VAlign_Top);
		OSlot->SetPadding(FMargin(0.f, 110.f, 16.f, 0.f));
	}
}

FString USquadDeployWidget::MakeSignature() const
{
	const ASquadPlayerController* P = PC.Get();
	const ATacticalPlan* Plan = P ? P->GetTacticalPlan() : nullptr;
	const ASquadPlayerState* PS = P ? P->GetSquadPlayerState() : nullptr;
	if (!Plan || !PS)
	{
		return TEXT("none");
	}
	FString Sig = FString::Printf(TEXT("%d|%d|%d|"), static_cast<int32>(PS->TacticalRole), P->PlayerSquadId, Plan->IsSupplyOpen() ? 1 : 0);
	for (const int32 N : Plan->GetSupplyPool())
	{
		Sig += FString::Printf(TEXT("%d,"), N);
	}
	for (const FSquadSupply& S : Plan->GetSquadSupplies())
	{
		Sig += FString::Printf(TEXT("[%d %s "), S.SquadId, *S.Commander);
		for (const int32 N : S.Stash)
		{
			Sig += FString::Printf(TEXT("%d,"), N);
		}
	}
	for (const FSupplyFit& F : Plan->GetSupplyFits())
	{
		Sig += FString::Printf(TEXT("{%s %d %d}"), F.Soldier ? *F.Soldier->GetName() : TEXT("-"), static_cast<int32>(F.Item), F.Count);
	}
	for (const ASoldier* S : OwnSoldiers(*P))
	{
		const FLootInventory& Inv = S->GetInventory();
		Sig += FString::Printf(TEXT("<%d %s>"), S->GetSquadNumber(), Inv.Weapons.Num() > 0 ? *SquadLoot::WeaponName(Inv.Weapons[0].Weapon) : TEXT("-"));
	}
	return Sig;
}

void USquadDeployWidget::RebuildSupply()
{
	UWidgetTree& Tree = *WidgetTree;
	SupplyList->ClearChildren();
	ASquadPlayerController* P = PC.Get();
	const ATacticalPlan* Plan = P ? P->GetTacticalPlan() : nullptr;
	const ASquadPlayerState* PS = P ? P->GetSquadPlayerState() : nullptr;
	if (!Plan || !PS)
	{
		AddV(SupplyList, MakeText(Tree, TEXT("Waiting for the team plan..."), EFont::Body, 11, TextFaint));
		return;
	}
	const bool bCommand = PS->HasCommandRole();
	const ESquadTeam Team = P->PlayerTeam;

	// Team pool.
	AddV(SupplyList, MakeText(Tree, TEXT("TEAM POOL"), EFont::Label, 9, TextFaint), FMargin(0.f, 0.f, 0.f, 4.f));
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		for (const ESupplyItem Item : AllItems)
		{
			UVerticalBox* Cell = Tree.ConstructWidget<UVerticalBox>();
			const int32 N = Plan->GetPoolCount(Item);
			AddV(Cell, MakeText(Tree, SquadSupply::ItemTag(Item), EFont::Label, 8, TextFaint, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			AddV(Cell, MakeText(Tree, FString::FromInt(N), EFont::Numeric, 18, N > 0 ? Accent : TextFaint, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			AddH(Row, Cell, true);
		}
		AddV(SupplyList, MakePanel(Tree, Row, FMargin(4.f, 6.f), FLinearColor(0.f, 0.f, 0.f, 0.3f), Edge), FMargin(0.f, 0.f, 0.f, 10.f));
	}

	// Squads.
	AddV(SupplyList, MakeText(Tree, bCommand ? TEXT("SQUADS  (+ / - TO HAND OUT)") : TEXT("SQUADS  (CO / XO HAND OUT)"), EFont::Label, 9, TextFaint),
		FMargin(0.f, 0.f, 0.f, 4.f));
	for (const FSquadSupply& Squad : Plan->GetSquadSupplies())
	{
		const bool bMine = Squad.SquadId == P->PlayerSquadId;
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		const FString Who = Squad.Commander.IsEmpty() ? FString::Printf(TEXT("Bot squad %d"), Squad.SquadId + 1) : Squad.Commander;
		AddV(Box, MakeText(Tree, FString::Printf(TEXT("%d  %s"), Squad.SquadId + 1, *Who), EFont::Body, 12, bMine ? TextHi : TextLo));
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		for (const ESupplyItem Item : AllItems)
		{
			const int32 Have = Squad.Stash.IsValidIndex(static_cast<int32>(Item)) ? Squad.Stash[static_cast<int32>(Item)] : 0;
			UVerticalBox* Cell = Tree.ConstructWidget<UVerticalBox>();
			AddV(Cell, MakeText(Tree, SquadSupply::ItemTag(Item), EFont::Label, 7, TextFaint, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			AddV(Cell, MakeText(Tree, FString::FromInt(Have), EFont::Numeric, 14, Have > 0 ? TextHi : TextFaint, ETextJustify::Center), FMargin(0.f), HAlign_Center);
			if (bCommand)
			{
				UHorizontalBox* Buttons = Tree.ConstructWidget<UHorizontalBox>();
				const int32 SquadId = Squad.SquadId;
				AddH(Buttons, SmallButton(TEXT("-"), [P, Item, SquadId]() { P->AssignSupply(Item, SquadId, -1); }, Have > 0), false, FMargin(0.f, 0.f, 1.f, 0.f));
				AddH(Buttons, SmallButton(TEXT("+"), [P, Item, SquadId]() { P->AssignSupply(Item, SquadId, 1); }, Plan->GetPoolCount(Item) > 0));
				AddV(Cell, Buttons, FMargin(0.f, 2.f, 0.f, 0.f), HAlign_Center);
			}
			AddH(Row, Cell, true);
		}
		AddV(Box, Row, FMargin(0.f, 3.f, 0.f, 0.f));
		AddV(SupplyList, MakePanel(Tree, Box, FMargin(8.f, 5.f), bMine ? PanelRaised : FLinearColor(1.f, 1.f, 1.f, 0.02f),
			bMine ? Accent * FLinearColor(1.f, 1.f, 1.f, 0.4f) : FLinearColor(0.f, 0.f, 0.f, 0.f)), FMargin(0.f, 2.f));
	}
	(void)Team;
}

void USquadDeployWidget::RebuildLoadout()
{
	UWidgetTree& Tree = *WidgetTree;
	LoadoutList->ClearChildren();
	ASquadPlayerController* P = PC.Get();
	const ATacticalPlan* Plan = P ? P->GetTacticalPlan() : nullptr;
	if (!Plan)
	{
		return;
	}
	const ESquadTeam Team = P->PlayerTeam;
	const TArray<ASoldier*> Soldiers = OwnSoldiers(*P);

	// Stash.
	AddV(LoadoutList, MakeText(Tree, FString::Printf(TEXT("SQUAD %d STASH"), P->PlayerSquadId + 1), EFont::Label, 9, TextFaint), FMargin(0.f, 0.f, 0.f, 4.f));
	bool bAny = false;
	for (const ESupplyItem Item : AllItems)
	{
		const int32 Have = Plan->GetStashCount(P->PlayerSquadId, Item);
		if (Have <= 0)
		{
			continue;
		}
		bAny = true;
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, MakeText(Tree, FString::Printf(TEXT("%d x"), Have), EFont::Numeric, 14, Accent), false, FMargin(0.f, 0.f, 8.f, 0.f));
		AddH(Row, MakeText(Tree, SquadSupply::ItemName(Item, Team), EFont::Body, 12, TextHi), true);
		AddH(Row, MakeText(Tree, TEXT("FIT"), EFont::Label, 8, TextFaint), false, FMargin(0.f, 0.f, 4.f, 0.f));
		for (ASoldier* S : Soldiers)
		{
			TWeakObjectPtr<ASoldier> Weak = S;
			AddH(Row, SmallButton(FString::FromInt(S->GetSquadNumber()), [P, Weak, Item]() { P->FitSupply(Weak.Get(), Item, 1); }),
				false, FMargin(1.f, 0.f));
		}
		AddH(Row, SmallButton(TEXT("RETURN"), [P, Item]() { P->ReturnSupply(Item); }), false, FMargin(6.f, 0.f, 0.f, 0.f));
		AddV(LoadoutList, MakePanel(Tree, Row, FMargin(8.f, 4.f), FLinearColor(1.f, 1.f, 1.f, 0.03f), FLinearColor(0.f, 0.f, 0.f, 0.f)), FMargin(0.f, 1.f));
	}
	if (!bAny)
	{
		UTextBlock* Empty = MakeText(Tree, TEXT("Empty. The CO / XO hand out supplies from the team pool."), EFont::Body, 11, TextFaint);
		Empty->SetAutoWrapText(true);
		AddV(LoadoutList, Empty, FMargin(0.f, 0.f, 0.f, 2.f));
	}

	// Soldiers.
	AddV(LoadoutList, MakeText(Tree, TEXT("SOLDIERS"), EFont::Label, 9, TextFaint), FMargin(0.f, 10.f, 0.f, 4.f));
	for (ASoldier* S : Soldiers)
	{
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Head, Fixed(Tree, MakeText(Tree, FString::FromInt(S->GetSquadNumber()), EFont::Numeric, 18, Accent), 22.f));
		const FLootInventory& Inv = S->GetInventory();
		const FString Gun = Inv.Weapons.Num() > 0 ? SquadLoot::WeaponName(Inv.Weapons[0].Weapon) : FString(TEXT("-"));
		AddH(Head, MakeText(Tree, Gun, EFont::Body, 13, TextHi), true);
		AddH(Head, MakeText(Tree, FString::Printf(TEXT("GREN %d  MED %d"), Inv.Grenades, Inv.Medkits), EFont::Label, 8, TextFaint));
		AddV(Box, Head);

		UHorizontalBox* Fits = Tree.ConstructWidget<UHorizontalBox>();
		bool bFitted = false;
		for (const ESupplyItem Item : AllItems)
		{
			const int32 N = Plan->GetFittedCount(S, Item);
			if (N <= 0)
			{
				continue;
			}
			bFitted = true;
			TWeakObjectPtr<ASoldier> Weak = S;
			UHorizontalBox* Chip = Tree.ConstructWidget<UHorizontalBox>();
			AddH(Chip, MakeText(Tree, FString::Printf(TEXT("+%d %s"), N, SquadSupply::IsWeapon(Item) ? *SquadSupply::ItemName(Item, Team).ToUpper() : SquadSupply::ItemTag(Item)),
				EFont::Label, 8, Good), false, FMargin(0.f, 0.f, 4.f, 0.f));
			AddH(Chip, SmallButton(TEXT("x"), [P, Weak, Item]() { P->FitSupply(Weak.Get(), Item, -1); }));
			AddH(Fits, MakePanel(Tree, Chip, FMargin(5.f, 1.f), FLinearColor(0.f, 0.f, 0.f, 0.3f), Good * FLinearColor(1.f, 1.f, 1.f, 0.5f)),
				false, FMargin(0.f, 0.f, 4.f, 0.f));
		}
		if (bFitted)
		{
			AddV(Box, Fits, FMargin(22.f, 3.f, 0.f, 0.f));
		}
		AddV(LoadoutList, MakePanel(Tree, Box, FMargin(8.f, 5.f), FLinearColor(1.f, 1.f, 1.f, 0.02f), FLinearColor(0.f, 0.f, 0.f, 0.f)), FMargin(0.f, 1.f));
	}
}

void USquadDeployWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Age += InDeltaTime;
	ASquadPlayerController* P = PC.Get();
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	if (!P || !GS)
	{
		return;
	}
	const ASquadPlayerState* PS = P->GetSquadPlayerState();
	const float Left = GS->GetDeploymentTimeLeft();
	const bool bFinal = Left <= 10.f;

	// Banner.
	TimerText->SetText(FText::FromString(Clock(Left)));
	TimerText->SetColorAndOpacity(FSlateColor(bFinal ? Accent : TextHi));
	AlliedReadyText->SetText(FText::FromString(FString::Printf(TEXT("ALLIES  %d / %d READY"), GS->GetReadyCount(ESquadTeam::Allies), GS->GetPlayerCount(ESquadTeam::Allies))));
	AxisReadyText->SetText(FText::FromString(FString::Printf(TEXT("AXIS  %d / %d READY"), GS->GetReadyCount(ESquadTeam::Axis), GS->GetPlayerCount(ESquadTeam::Axis))));
	const bool bReady = PS && PS->bDeployReady;
	ReadyLabel->SetText(FText::FromString(bReady ? TEXT("NOT READY") : TEXT("READY")));
	ReadyLabel->SetColorAndOpacity(FSlateColor(Hex(18, 22, 24))); // Dark text on the amber primary button.
	const bool bCommand = PS && PS->HasCommandRole();
	HintText->SetText(FText::FromString(bReady ? TEXT("READY - WAITING FOR THE OTHER PLAYERS")
		: bCommand ? TEXT("PLAN ON THE TACTICAL MAP (M) AND HAND OUT SUPPLIES, THEN PRESS READY")
		: TEXT("FIT YOUR SQUAD (TAB) AND PRESS READY")));

	// Countdown.
	CountdownBox->SetVisibility(bFinal && Left > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	CountdownText->SetText(FText::AsNumber(FMath::Max(1, FMath::CeilToInt(Left))));

	// Panels: the loadout follows Tab and makes way for the tactical map; lists rebuild when their data changes.
	LoadoutPanel->SetVisibility(P->IsLoadoutOpen() && !P->IsTacticalMapOpen() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	const FString Sig = MakeSignature();
	if (Sig != LastSignature)
	{
		LastSignature = Sig;
		Actions.Reset();
		RebuildSupply();
		RebuildLoadout();
	}

	// GDD §10.7: the tactical map opens for the CO and XO when the phase starts.
	if (!bAutoOpenedMap && bCommand)
	{
		bAutoOpenedMap = true;
		P->SetTacticalMapOpen(true);
	}
	if (Age > 5.f)
	{
		bAutoOpenedMap = true; // Roles arrive within moments; after that, leave the map to the player.
	}
}

void USquadDeployWidget::OnReadyClicked()
{
	ASquadPlayerController* P = PC.Get();
	const ASquadPlayerState* PS = P ? P->GetSquadPlayerState() : nullptr;
	if (P && PS)
	{
		P->SetDeployReady(!PS->bDeployReady);
	}
}
