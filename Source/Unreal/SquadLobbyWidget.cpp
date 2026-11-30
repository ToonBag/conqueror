#include "SquadLobbyWidget.h"

#include "SquadDeployWidget.h" // USquadUIAction
#include "SquadPlayerController.h" // complete type for SquadDeployWidget.h
#include "SquadLobbySubsystem.h"
#include "SquadUIStyle.h"
#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"

using namespace SquadUI;

namespace
{
	constexpr float PartyWidth = 380.f;
	constexpr float TopBarHeight = 64.f;
	constexpr double ToastSeconds = 6.0;

	const TCHAR* const TabNames[] = { TEXT("Play"), TEXT("Social"), TEXT("Regiment"), TEXT("Profile"), TEXT("Leaderboards"), TEXT("Settings") };
	const TCHAR* const WindowModes[] = { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed") };
	const TCHAR* const Qualities[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	const float FrameLimits[] = { 30.f, 60.f, 120.f, 144.f, 0.f };
	const TCHAR* const AudioSection = TEXT("/Script/Unreal.SquadAudio"); // Shared with the in-match audio widget.

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, bool bFill = false, const FMargin& Pad = FMargin(0.f), EVerticalAlignment VAlign = VAlign_Center)
	{
		UHorizontalBoxSlot* HSlot = Box->AddChildToHorizontalBox(Child);
		HSlot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		HSlot->SetPadding(Pad);
		HSlot->SetVerticalAlignment(VAlign);
		return HSlot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Pad = FMargin(0.f), EHorizontalAlignment HAlign = HAlign_Fill, bool bFill = false)
	{
		UVerticalBoxSlot* VSlot = Box->AddChildToVerticalBox(Child);
		VSlot->SetPadding(Pad);
		VSlot->SetHorizontalAlignment(HAlign);
		VSlot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		return VSlot;
	}

	UWidget* Sized(UWidgetTree& Tree, UWidget* Child, float Width, float Height = 0.f)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		if (Width > 0.f) { Box->SetWidthOverride(Width); }
		if (Height > 0.f) { Box->SetHeightOverride(Height); }
		Box->SetContent(Child);
		return Box;
	}

	UTextBlock* Wrapped(UTextBlock* Text)
	{
		Text->SetAutoWrapText(true);
		return Text;
	}

	FString Clock(double Seconds)
	{
		const int32 S = FMath::Max(0, FMath::FloorToInt(Seconds));
		return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
	}

	FString ModeName(const FString& Mode)
	{
		return Mode == TEXT("ranked") ? TEXT("RANKED") : Mode == TEXT("opens") ? TEXT("OPENS") : Mode.ToUpper();
	}

	FLinearColor StatusColor(const FString& Status)
	{
		return Status == TEXT("In match") ? Warn : Status == TEXT("In queue") ? Accent : Good;
	}
}

USquadLobbySubsystem* USquadLobbyWidget::Lobby() const
{
	return USquadLobbySubsystem::Get(this);
}

TSharedRef<SWidget> USquadLobbyWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UButton* USquadLobbyWidget::ActionButton(const FString& Label, TFunction<void()> Fn, bool bPrimary, bool bEnabled)
{
	UButton* Button = MakeButton(*WidgetTree, Label, nullptr, bPrimary);
	Button->SetIsEnabled(bEnabled);
	USquadUIAction* Action = NewObject<USquadUIAction>(this);
	Action->Fn = MoveTemp(Fn);
	Actions.Add(Action);
	Button->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
	return Button;
}

UButton* USquadLobbyWidget::SmallButton(const FString& Label, TFunction<void()> Fn, const FLinearColor& Color)
{
	UWidgetTree& Tree = *WidgetTree;
	UButton* Button = Tree.ConstructWidget<UButton>();
	FButtonStyle Style;
	FLinearColor Fill = Color;
	Fill.A = 0.12f;
	FLinearColor Hover = Color;
	Hover.A = 0.28f;
	Style.SetNormal(PanelBrush(Fill, Color * FLinearColor(1.f, 1.f, 1.f, 0.6f)));
	Style.SetHovered(PanelBrush(Hover, Color));
	Style.SetPressed(PanelBrush(Ink, Color));
	Style.SetNormalPadding(FMargin(8.f, 2.f));
	Style.SetPressedPadding(FMargin(8.f, 3.f, 8.f, 1.f));
	Button->SetStyle(Style);
	Button->SetContent(MakeText(Tree, Label, EFont::Label, 9, Color, ETextJustify::Center));
	USquadUIAction* Action = NewObject<USquadUIAction>(this);
	Action->Fn = MoveTemp(Fn);
	Actions.Add(Action);
	Button->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
	return Button;
}

void USquadLobbyWidget::BuildTree()
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Root = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Root;

	// Shade the left and bottom of the backdrop so the panels read over any scene.
	{
		UBorder* Shade = Tree.ConstructWidget<UBorder>();
		Shade->SetBrush(PanelBrush(Hex(5, 8, 10, 0.35f), FLinearColor::Transparent, 0.f));
		Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Shade);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// Top bar.
	{
		UOverlaySlot* OSlot = Root->AddChildToOverlay(BuildTopBar());
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Top);
	}

	// Tab content, left of the party panel.
	{
		UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
		ContentBox = Tree.ConstructWidget<UVerticalBox>();
		Scroll->AddChild(ContentBox);
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Scroll);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
		OSlot->SetPadding(FMargin(48.f, TopBarHeight + 34.f, PartyWidth + 48.f + 28.f, 110.f));
	}

	// Party panel, right.
	{
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Sized(Tree, BuildPartyPanel(), PartyWidth));
		OSlot->SetHorizontalAlignment(HAlign_Right);
		OSlot->SetVerticalAlignment(VAlign_Top);
		OSlot->SetPadding(FMargin(0.f, TopBarHeight + 34.f, 48.f, 0.f));
	}

	// Queue bar, bottom centre.
	{
		QueueBar = BuildQueueBar();
		UOverlaySlot* OSlot = Root->AddChildToOverlay(QueueBar);
		OSlot->SetHorizontalAlignment(HAlign_Center);
		OSlot->SetVerticalAlignment(VAlign_Bottom);
		OSlot->SetPadding(FMargin(0.f, 0.f, PartyWidth, 28.f));
	}

	// Notices, bottom right under the party panel.
	{
		ToastBox = Tree.ConstructWidget<UVerticalBox>();
		ToastBox->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* OSlot = Root->AddChildToOverlay(Sized(Tree, ToastBox, PartyWidth));
		OSlot->SetHorizontalAlignment(HAlign_Right);
		OSlot->SetVerticalAlignment(VAlign_Bottom);
		OSlot->SetPadding(FMargin(0.f, 0.f, 48.f, 28.f));
	}

	// Sign-in, over everything.
	{
		SignInPanel = BuildSignIn();
		UOverlaySlot* OSlot = Root->AddChildToOverlay(SignInPanel);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
	}

	SetTab(ETab::Play);
	Refresh();
}

UWidget* USquadLobbyWidget::BuildTopBar()
{
	UWidgetTree& Tree = *WidgetTree;
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	{
		UVerticalBox* Title = Tree.ConstructWidget<UVerticalBox>();
		AddV(Title, MakeText(Tree, TEXT("WORLD WAR II  ·  SQUAD TACTICS"), EFont::Label, 8, Accent));
		AddV(Title, MakeText(Tree, TEXT("SQUAD COMMAND"), EFont::Display, 24, TextHi), FMargin(0.f, -4.f, 0.f, 0.f));
		AddH(Row, Title, false, FMargin(0.f, 0.f, 40.f, 0.f));
	}
	for (int32 i = 0; i < static_cast<int32>(ETab::Count); ++i)
	{
		UButton* Button = Tree.ConstructWidget<UButton>();
		FButtonStyle Style;
		Style.SetNormal(PanelBrush(FLinearColor::Transparent, FLinearColor::Transparent, 0.f));
		Style.SetHovered(PanelBrush(Hex(240, 178, 60, 0.08f), FLinearColor::Transparent, 0.f));
		Style.SetPressed(PanelBrush(Hex(240, 178, 60, 0.16f), FLinearColor::Transparent, 0.f));
		Style.SetNormalPadding(FMargin(14.f, 6.f));
		Style.SetPressedPadding(FMargin(14.f, 7.f, 14.f, 5.f));
		Button->SetStyle(Style);
		UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
		UTextBlock* Label = MakeText(Tree, FString(TabNames[i]).ToUpper(), EFont::Heading, 13, TextLo, ETextJustify::Center);
		AddV(Content, Label, FMargin(0.f), HAlign_Center);
		UWidget* Bar = MakeBar(Tree, Accent, 0.f, 2.f);
		AddV(Content, Bar, FMargin(0.f, 4.f, 0.f, 0.f));
		Button->SetContent(Content);
		TabLabels.Add(Label);
		TabBars.Add(Bar);
		const ETab Tab = static_cast<ETab>(i);
		USquadUIAction* Action = NewObject<USquadUIAction>(this);
		Action->Fn = [this, Tab]() { SetTab(Tab); };
		Actions.Add(Action);
		Button->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
		AddH(Row, Button);
	}
	AddH(Row, Tree.ConstructWidget<USpacer>(), true);
	{
		// Player chip: name, rank and ELO, connection state.
		UVerticalBox* Chip = Tree.ConstructWidget<UVerticalBox>();
		ChipName = MakeText(Tree, TEXT(""), EFont::Heading, 15, TextHi, ETextJustify::Right);
		ChipRank = MakeText(Tree, TEXT(""), EFont::Label, 9, TextLo, ETextJustify::Right);
		ChipStatus = MakeText(Tree, TEXT(""), EFont::Label, 8, Good, ETextJustify::Right);
		UHorizontalBox* NameRow = Tree.ConstructWidget<UHorizontalBox>();
		AddH(NameRow, ChipStatus, false, FMargin(0.f, 0.f, 10.f, 0.f));
		AddH(NameRow, ChipName);
		AddV(Chip, NameRow, FMargin(0.f), HAlign_Right);
		AddV(Chip, ChipRank, FMargin(0.f), HAlign_Right);
		AddH(Row, MakePanel(Tree, Chip, FMargin(14.f, 6.f)));
	}
	UWidget* Panel = MakePanel(Tree, Row, FMargin(48.f, 8.f), Hex(8, 11, 13, 0.88f), Edge, true, true);
	return Sized(Tree, Panel, 0.f, TopBarHeight + 8.f);
}

UWidget* USquadLobbyWidget::BuildPartyPanel()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	{
		UHorizontalBox* Head = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Head, MakeSectionHeader(Tree, TEXT("Party")), true);
		PartyCount = MakeText(Tree, TEXT(""), EFont::Numeric, 11, TextLo);
		AddH(Head, PartyCount, false, FMargin(10.f, 0.f, 0.f, 0.f));
		AddV(Box, Head, FMargin(0.f, 0.f, 0.f, 8.f));
	}
	PartyList = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, PartyList);
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		InviteField = MakeTextField(Tree, TEXT("Player name"));
		AddH(Row, InviteField, true);
		AddH(Row, ActionButton(TEXT("Invite"), [this]()
		{
			if (USquadLobbySubsystem* L = Lobby(); L && InviteField && !InviteField->GetText().IsEmpty())
			{
				L->InviteToParty(InviteField->GetText().ToString());
				InviteField->SetText(FText::GetEmpty());
			}
		}), false, FMargin(8.f, 0.f, 0.f, 0.f));
		InviteRow = Row;
		AddV(Box, Row, FMargin(0.f, 10.f, 0.f, 0.f));
	}
	{
		UButton* Leave = ActionButton(TEXT("Leave party"), [this]() { if (USquadLobbySubsystem* L = Lobby()) { L->LeaveParty(); } });
		LeaveButton = Leave;
		AddV(Box, Leave, FMargin(0.f, 10.f, 0.f, 0.f), HAlign_Right);
	}
	InvitesBox = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, InvitesBox, FMargin(0.f, 6.f, 0.f, 0.f));
	return MakePanel(Tree, Box, FMargin(16.f, 14.f), PanelFill, Edge, true, true);
}

UWidget* USquadLobbyWidget::BuildQueueBar()
{
	UWidgetTree& Tree = *WidgetTree;
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	{
		UVerticalBox* Left = Tree.ConstructWidget<UVerticalBox>();
		QueueTitle = MakeText(Tree, TEXT(""), EFont::Label, 10, Accent);
		QueueState = MakeText(Tree, TEXT(""), EFont::Label, 9, TextLo);
		AddV(Left, QueueTitle);
		AddV(Left, QueueState);
		AddH(Row, Left);
	}
	AddH(Row, MakeBar(Tree, Edge, 1.f, 34.f), false, FMargin(18.f, 0.f));
	QueueTimer = MakeText(Tree, TEXT("00:00"), EFont::Numeric, 24, TextHi);
	AddH(Row, QueueTimer);
	UButton* Cancel = ActionButton(TEXT("Cancel"), [this]() { if (USquadLobbySubsystem* L = Lobby()) { L->LeaveQueue(); } });
	QueueCancel = Cancel;
	AddH(Row, Cancel, false, FMargin(22.f, 0.f, 0.f, 0.f));
	UWidget* Panel = MakePanel(Tree, Row, FMargin(22.f, 10.f), PanelFill, Edge, true, true);
	Panel->SetVisibility(ESlateVisibility::Collapsed);
	return Panel;
}

UWidget* USquadLobbyWidget::BuildSignIn()
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Over = Tree.ConstructWidget<UOverlay>();
	{
		UBorder* Dim = Tree.ConstructWidget<UBorder>();
		Dim->SetBrush(PanelBrush(Hex(5, 8, 10, 0.72f), FLinearColor::Transparent, 0.f));
		UOverlaySlot* OSlot = Over->AddChildToOverlay(Dim);
		OSlot->SetHorizontalAlignment(HAlign_Fill);
		OSlot->SetVerticalAlignment(VAlign_Fill);
	}
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, MakeSectionHeader(Tree, TEXT("Sign in")), FMargin(0.f, 0.f, 0.f, 10.f));
	AddV(Box, Wrapped(MakeText(Tree, TEXT("Choose the name other players will see. This is a development sign-in: Steam sign-in replaces it later."),
		EFont::Body, 12, TextLo)), FMargin(0.f, 0.f, 0.f, 12.f));
	SignInField = MakeTextField(Tree, TEXT("Name (3-20 letters, digits, - or _)"));
	if (USquadLobbySubsystem* L = Lobby())
	{
		SignInField->SetText(FText::FromString(L->GetSavedName()));
	}
	AddV(Box, SignInField);
	AddV(Box, ActionButton(TEXT("Sign in"), [this]()
	{
		if (USquadLobbySubsystem* L = Lobby(); L && SignInField)
		{
			L->SignIn(SignInField->GetText().ToString());
		}
	}, true), FMargin(0.f, 12.f, 0.f, 0.f), HAlign_Right);
	SignInStatus = Wrapped(MakeText(Tree, TEXT(""), EFont::Label, 10, Warn));
	AddV(Box, SignInStatus, FMargin(0.f, 10.f, 0.f, 0.f));
	UWidget* Panel = Sized(Tree, MakePanel(Tree, Box, FMargin(22.f, 18.f), PanelFill, Edge, true, true), 460.f);
	UOverlaySlot* OSlot = Over->AddChildToOverlay(Panel);
	OSlot->SetHorizontalAlignment(HAlign_Center);
	OSlot->SetVerticalAlignment(VAlign_Center);
	Over->SetVisibility(ESlateVisibility::Collapsed);
	return Over;
}

void USquadLobbyWidget::SetTab(ETab Tab)
{
	ActiveTab = Tab;
	for (int32 i = 0; i < TabLabels.Num(); ++i)
	{
		const bool bActive = i == static_cast<int32>(Tab);
		TabLabels[i]->SetColorAndOpacity(FSlateColor(bActive ? TextHi : TextLo));
		TabBars[i]->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	LastContentKey.Reset();
	RebuildContent();
}

void USquadLobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	USquadLobbySubsystem* L = Lobby();
	if (!L)
	{
		return;
	}
	if (L->GetRevision() != LastRevision)
	{
		LastRevision = L->GetRevision();
		Refresh();
	}
	RefreshToasts();
	const double Now = FPlatformTime::Seconds();
	const FLobbyParty& Party = L->GetParty();
	if (Party.bQueued && QueueTimer)
	{
		QueueTimer->SetText(FText::FromString(Clock(Now - Party.QueueStart)));
	}
	const TArray<FLobbyInvite>& Invites = L->GetInvites();
	for (int32 i = 0; i < InviteTimers.Num() && i < Invites.Num(); ++i)
	{
		InviteTimers[i]->SetText(FText::FromString(FString::Printf(TEXT("%ds"), FMath::Max(0, FMath::CeilToInt(Invites[i].ExpiresAt - Now)))));
	}
}

void USquadLobbyWidget::Refresh()
{
	USquadLobbySubsystem* L = Lobby();
	if (!L || !ChipName)
	{
		return;
	}
	const bool bOnline = L->GetConnection() == ELobbyConnection::Online;
	const FLobbyPlayer& Me = L->GetMe();
	ChipName->SetText(FText::FromString(bOnline ? Me.Name : TEXT("NOT SIGNED IN")));
	ChipRank->SetText(FText::FromString(bOnline ? FString::Printf(TEXT("%s  ·  ELO %04d"), *Me.Rank.ToUpper(), Me.Elo) : TEXT("")));
	ChipStatus->SetText(FText::FromString(bOnline ? TEXT("ONLINE") : L->GetConnection() == ELobbyConnection::Connecting ? TEXT("CONNECTING") : TEXT("OFFLINE")));
	ChipStatus->SetColorAndOpacity(FSlateColor(bOnline ? Good : L->GetConnection() == ELobbyConnection::Connecting ? Accent : Danger));

	// Sign-in panel: until signed in, or after a refusal.
	const bool bNeedSignIn = !L->WantsOnline();
	SignInPanel->SetVisibility(bNeedSignIn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	SignInStatus->SetText(FText::FromString(L->GetConnection() == ELobbyConnection::Refused ? L->GetStatusText() : FString()));

	RefreshPartyList();
	RefreshInvites();

	// Queue bar.
	const FLobbyParty& Party = L->GetParty();
	QueueBar->SetVisibility(bOnline && Party.bQueued ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Party.bQueued)
	{
		QueueTitle->SetText(FText::FromString(FString::Printf(TEXT("SEARCHING  ·  %s  ·  %s"), *ModeName(Party.QueueMode),
			*USquadLobbySubsystem::MapDisplayName(Party.QueueMap).ToUpper())));
		const FString State = Party.QueueState == TEXT("found") ? TEXT("Match found: the server is loading the map")
			: Party.QueueState == TEXT("waiting_server") ? TEXT("Match ready: waiting for a free server")
			: TEXT("Looking for players");
		QueueState->SetText(FText::FromString(State.ToUpper()));
		QueueState->SetColorAndOpacity(FSlateColor(Party.QueueState == TEXT("found") ? Good : TextLo));
		QueueCancel->SetVisibility(L->IsLeader() && Party.QueueState != TEXT("found") ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	RebuildContent();
}

void USquadLobbyWidget::RefreshPartyList()
{
	USquadLobbySubsystem* L = Lobby();
	UWidgetTree& Tree = *WidgetTree;
	PartyList->ClearChildren();
	const FLobbyParty& Party = L->GetParty();
	const bool bOnline = L->GetConnection() == ELobbyConnection::Online;
	const bool bLeader = L->IsLeader();
	PartyCount->SetText(FText::FromString(bOnline ? FString::Printf(TEXT("%02d / %02d"), Party.Members.Num(), Party.MaxSize) : TEXT("")));
	if (!bOnline)
	{
		AddV(PartyList, Wrapped(MakeText(Tree, L->GetStatusText().IsEmpty() ? TEXT("Not connected to the lobby.") : L->GetStatusText(), EFont::Body, 12, TextLo)));
	}
	for (const FLobbyPlayer& P : Party.Members)
	{
		const bool bMe = P.Id == L->GetMe().Id;
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, Sized(Tree, P.Id == Party.LeaderId ? MakeTag(Tree, TEXT("LEAD"), Accent) : Tree.ConstructWidget<USpacer>(), 44.f), false, FMargin(0.f, 0.f, 8.f, 0.f));
		{
			UVerticalBox* Who = Tree.ConstructWidget<UVerticalBox>();
			AddV(Who, MakeText(Tree, P.Name, EFont::Heading, 14, bMe ? Accent : TextHi));
			AddV(Who, MakeText(Tree, FString::Printf(TEXT("%s  ·  %04d"), *P.Rank.ToUpper(), P.Elo), EFont::Label, 8, TextFaint));
			AddH(Row, Who, true);
		}
		AddH(Row, MakeText(Tree, P.Status.ToUpper(), EFont::Label, 8, StatusColor(P.Status)), false, FMargin(8.f, 0.f));
		if (bLeader && !bMe)
		{
			const FString Id = P.Id;
			AddH(Row, SmallButton(TEXT("KICK"), [this, Id]() { if (USquadLobbySubsystem* L2 = Lobby()) { L2->KickFromParty(Id); } }, Danger));
		}
		AddV(PartyList, MakePanel(Tree, Row, FMargin(10.f, 6.f), bMe ? PanelRaised : Hex(12, 16, 18, 0.5f)), FMargin(0.f, 2.f));
	}
	if (bOnline && Party.Members.Num() == 1)
	{
		AddV(PartyList, Wrapped(MakeText(Tree, TEXT("Invite players by name to queue together; a party always plays on one team."), EFont::Body, 11, TextFaint)),
			FMargin(0.f, 8.f, 0.f, 0.f));
	}
	InviteRow->SetVisibility(bLeader ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LeaveButton->SetVisibility(bOnline && Party.Members.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void USquadLobbyWidget::RefreshInvites()
{
	USquadLobbySubsystem* L = Lobby();
	UWidgetTree& Tree = *WidgetTree;
	InvitesBox->ClearChildren();
	InviteTimers.Reset();
	if (L->GetInvites().Num() == 0)
	{
		return;
	}
	AddV(InvitesBox, MakeSectionHeader(Tree, TEXT("Invites")), FMargin(0.f, 8.f, 0.f, 6.f));
	for (const FLobbyInvite& Invite : L->GetInvites())
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		{
			UVerticalBox* Who = Tree.ConstructWidget<UVerticalBox>();
			AddV(Who, MakeText(Tree, Invite.From, EFont::Heading, 14, TextHi));
			AddV(Who, MakeText(Tree, FString::Printf(TEXT("PARTY OF %d"), Invite.PartySize), EFont::Label, 8, TextFaint));
			AddH(Row, Who, true);
		}
		UTextBlock* Timer = MakeText(Tree, TEXT(""), EFont::Numeric, 10, TextLo);
		InviteTimers.Add(Timer);
		AddH(Row, Timer, false, FMargin(6.f, 0.f));
		const FString Id = Invite.Id;
		AddH(Row, SmallButton(TEXT("ACCEPT"), [this, Id]() { if (USquadLobbySubsystem* L2 = Lobby()) { L2->RespondToInvite(Id, true); } }, Good), false, FMargin(4.f, 0.f));
		AddH(Row, SmallButton(TEXT("DECLINE"), [this, Id]() { if (USquadLobbySubsystem* L2 = Lobby()) { L2->RespondToInvite(Id, false); } }, TextLo));
		AddV(InvitesBox, MakePanel(Tree, Row, FMargin(10.f, 6.f), PanelRaised, Accent), FMargin(0.f, 2.f));
	}
}

void USquadLobbyWidget::RefreshToasts()
{
	USquadLobbySubsystem* L = Lobby();
	const double Now = FPlatformTime::Seconds();
	TArray<const FLobbyNotice*> Shown;
	for (const FLobbyNotice& N : L->GetNotices())
	{
		if (Now - N.Time < ToastSeconds)
		{
			Shown.Add(&N);
		}
	}
	FString Key;
	for (const FLobbyNotice* N : Shown)
	{
		Key += FString::Printf(TEXT("%f|"), N->Time);
	}
	if (Key == LastToastKey)
	{
		return;
	}
	LastToastKey = Key;
	UWidgetTree& Tree = *WidgetTree;
	ToastBox->ClearChildren();
	for (int32 i = FMath::Max(0, Shown.Num() - 4); i < Shown.Num(); ++i)
	{
		const FLobbyNotice& N = *Shown[i];
		const FLinearColor Color = N.Level == TEXT("error") ? Danger : N.Level == TEXT("warn") ? Warn : Good;
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, MakeBar(Tree, Color, 3.f, 18.f), false, FMargin(0.f, 0.f, 10.f, 0.f));
		AddH(Row, Wrapped(MakeText(Tree, N.Text, EFont::Body, 12, TextHi)), true);
		AddV(ToastBox, MakePanel(Tree, Row, FMargin(12.f, 8.f)), FMargin(0.f, 4.f, 0.f, 0.f));
	}
}

// ---------------------------------------------------------------- Tab content

void USquadLobbyWidget::RebuildContent()
{
	USquadLobbySubsystem* L = Lobby();
	if (!ContentBox || !L)
	{
		return;
	}
	// The PLAY cards follow the party and queue; other tabs only rebuild when opened (keeps text fields as typed).
	FString Key = FString::Printf(TEXT("%d"), static_cast<int32>(ActiveTab));
	if (ActiveTab == ETab::Play || ActiveTab == ETab::Profile)
	{
		const FLobbyParty& P = L->GetParty();
		// Includes the map choice (selected and searched-for), so picking a map redraws the MAP row at once.
		Key += FString::Printf(TEXT("|%d|%d|%d|%s|%s|%s|%d|%s|%s|%d"), static_cast<int32>(L->GetConnection()), L->IsLeader() ? 1 : 0, P.Members.Num(),
			P.bQueued ? *P.QueueMode : TEXT("-"), *P.QueueState, *L->GetMe().Name, L->GetMe().Elo,
			*L->GetSelectedMap(), *P.QueueMap, L->GetMapPool().Num());
	}
	if (Key == LastContentKey)
	{
		return;
	}
	LastContentKey = Key;
	ContentBox->ClearChildren();
	UWidget* Content = nullptr;
	switch (ActiveTab)
	{
	case ETab::Play: Content = BuildPlayTab(); break;
	case ETab::Settings: Content = BuildSettingsTab(); break;
	case ETab::Profile: Content = BuildProfileTab(); break;
	case ETab::Social:
		Content = BuildComingSoon(TEXT("Social"), TEXT("M2"),
			TEXT("Friends (search by name, requests, online status and what they're doing), direct messages and party chat, a notification centre for invites, requests and match alerts, and blocking and reporting players."));
		break;
	case ETab::Regiment:
		Content = BuildComingSoon(TEXT("Regiment"), TEXT("M3"),
			TEXT("Persistent groups of up to 50 players with a shared name and tag, their own ELO and rank, a Commanding Officer, Executive Officers and Company Commanders, regiment chat, and the Regiment queue (5v5 and 10v10)."));
		break;
	case ETab::Leaderboards:
		Content = BuildComingSoon(TEXT("Leaderboards"), TEXT("M4"),
			TEXT("The top players and top regiments by ELO. The #1 regiment holds the rank of General of the Army. Arrives with the post-match ELO service."));
		break;
	default: break;
	}
	if (Content)
	{
		AddV(ContentBox, Content);
	}
}

UWidget* USquadLobbyWidget::BuildPlayTab()
{
	UWidgetTree& Tree = *WidgetTree;
	USquadLobbySubsystem* L = Lobby();
	const FLobbyParty& Party = L->GetParty();
	const bool bOnline = L->GetConnection() == ELobbyConnection::Online;
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, MakeSectionHeader(Tree, TEXT("Choose a battle")), FMargin(0.f, 0.f, 0.f, 12.f));

	// Map choice (GDD §3.4.1): the leader picks before searching; "Any map" matches with every party.
	if (bOnline && L->GetMapPool().Num() > 0)
	{
		const bool bCanPick = L->IsLeader() && !Party.bQueued;
		UHorizontalBox* MapRow = Tree.ConstructWidget<UHorizontalBox>();
		AddH(MapRow, MakeText(Tree, TEXT("MAP"), EFont::Label, 9, Accent), false, FMargin(0.f, 0.f, 14.f, 0.f), VAlign_Center);
		TArray<FString> Choices = { FString() };
		Choices.Append(L->GetMapPool());
		const FString Current = Party.bQueued ? Party.QueueMap : L->GetSelectedMap();
		for (const FString& Choice : Choices)
		{
			const FString C = Choice;
			AddH(MapRow, ActionButton(USquadLobbySubsystem::MapDisplayName(C),
				[this, C]() { if (USquadLobbySubsystem* Lb = Lobby()) { Lb->SetSelectedMap(C); } },
				/*bPrimary*/ C == Current, bCanPick), false, FMargin(0.f, 0.f, 8.f, 0.f), VAlign_Center);
		}
		if (!bCanPick && !Party.bQueued)
		{
			AddH(MapRow, MakeText(Tree, TEXT("THE PARTY LEADER PICKS THE MAP"), EFont::Label, 9, TextFaint), false, FMargin(8.f, 0.f, 0.f, 0.f), VAlign_Center);
		}
		AddV(Box, MapRow, FMargin(0.f, 0.f, 0.f, 12.f));
	}

	auto Why = [&](const FString& Mode, int32 MaxParty) -> FString
	{
		if (!bOnline) { return TEXT("Not connected to the lobby"); }
		if (Party.bQueued) { return Party.QueueMode == Mode ? TEXT("Searching...") : TEXT("Your party is searching for another mode"); }
		if (!L->IsLeader()) { return TEXT("The party leader starts the search"); }
		if (Party.Members.Num() > MaxParty) { return FString::Printf(TEXT("Party too big (max %d)"), MaxParty); }
		return FString();
	};

	UHorizontalBox* Cards = Tree.ConstructWidget<UHorizontalBox>();
	const FString OpensWhy = Why(TEXT("opens"), 32);
	const FString RankedWhy = Why(TEXT("ranked"), 5);
	AddH(Cards, BuildModeCard(TEXT("Opens"), TEXT("2v2 to 32v32  ·  half ELO"),
		TEXT("Loose matchmaking for any party size. Starts when both sides fill, or after a minute with at least two a side."), TEXT("opens"), OpensWhy.IsEmpty(), OpensWhy),
		true, FMargin(0.f, 0.f, 12.f, 0.f), VAlign_Fill);
	AddH(Cards, BuildModeCard(TEXT("Ranked"), TEXT("5v5  ·  full ELO"),
		TEXT("The ladder. Parties of up to five, matched against players of similar ELO."), TEXT("ranked"), RankedWhy.IsEmpty(), RankedWhy),
		true, FMargin(0.f, 0.f, 12.f, 0.f), VAlign_Fill);
	AddH(Cards, BuildModeCard(TEXT("Regiment"), TEXT("5v5 / 10v10  ·  regiment ELO"),
		TEXT("Your regiment queues as a party and fights for its own rating."), TEXT(""), false, TEXT("Coming with regiments (M3)")),
		true, FMargin(0.f), VAlign_Fill);
	AddV(Box, Cards);

	UHorizontalBox* Cards2 = Tree.ConstructWidget<UHorizontalBox>();
	AddH(Cards2, BuildModeCard(TEXT("Practice vs bots"), TEXT("any size  ·  no ELO"),
		TEXT("Your party against AI squads on a server of its own. Learn a map or try a plan."), TEXT(""), false, TEXT("Coming soon (M5)")),
		true, FMargin(0.f, 0.f, 12.f, 0.f), VAlign_Fill);
	AddH(Cards2, BuildModeCard(TEXT("Custom match"), TEXT("invite only  ·  no ELO"),
		TEXT("The party leader picks the map, team size, timers and friendly fire."), TEXT(""), false, TEXT("Coming soon (M5)")),
		true, FMargin(0.f, 0.f, 12.f, 0.f), VAlign_Fill);
	{
		// What's new.
		UVerticalBox* News = Tree.ConstructWidget<UVerticalBox>();
		AddV(News, MakeText(Tree, TEXT("WHAT'S NEW  ·  v0.82"), EFont::Label, 9, Accent), FMargin(0.f, 0.f, 0.f, 6.f));
		const TCHAR* Lines[] = {
			TEXT("Pick a map before you search, or take any map."),
			TEXT("Main menu and lobby: parties, Opens and Ranked matchmaking."),
			TEXT("Return to lobby from the debrief."),
			TEXT("Diorama art direction and tactical glass UI."),
			TEXT("Box selection; clicks pass through selected soldiers."),
		};
		for (const TCHAR* Line : Lines)
		{
			UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
			AddH(Row, MakeBar(Tree, Accent, 4.f, 4.f), false, FMargin(0.f, 0.f, 8.f, 0.f));
			AddH(Row, Wrapped(MakeText(Tree, Line, EFont::Body, 12, TextLo)), true);
			AddV(News, Row, FMargin(0.f, 3.f));
		}
		AddH(Cards2, MakePanel(Tree, News, FMargin(18.f, 14.f)), true, FMargin(0.f), VAlign_Fill);
	}
	AddV(Box, Cards2, FMargin(0.f, 12.f, 0.f, 0.f));
	return Box;
}

UWidget* USquadLobbyWidget::BuildModeCard(const FString& Title, const FString& Format, const FString& Body, const FString& Mode, bool bAvailable, const FString& Why)
{
	UWidgetTree& Tree = *WidgetTree;
	const bool bComingSoon = Mode.IsEmpty();
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, MakeText(Tree, Format.ToUpper(), EFont::Label, 9, bComingSoon ? TextFaint : Accent));
	AddV(Box, MakeText(Tree, Title.ToUpper(), EFont::Display, 22, bComingSoon ? TextLo : TextHi), FMargin(0.f, 0.f, 0.f, 6.f));
	AddV(Box, Wrapped(MakeText(Tree, Body, EFont::Body, 12, bComingSoon ? TextFaint : TextLo)), FMargin(0.f), HAlign_Fill, true);
	if (bComingSoon)
	{
		AddV(Box, MakeTag(Tree, Why.ToUpper(), TextFaint), FMargin(0.f, 12.f, 0.f, 0.f), HAlign_Left);
	}
	else
	{
		if (!Why.IsEmpty())
		{
			AddV(Box, Wrapped(MakeText(Tree, Why.ToUpper(), EFont::Label, 9, Warn)), FMargin(0.f, 10.f, 0.f, 0.f));
		}
		const FString M = Mode;
		// Unavailable: the outlined style, whose amber label stays readable when greyed out.
		AddV(Box, ActionButton(TEXT("Find match"), [this, M]() { if (USquadLobbySubsystem* L = Lobby()) { L->JoinQueue(M); } }, bAvailable, bAvailable),
			FMargin(0.f, 10.f, 0.f, 0.f), HAlign_Left);
	}
	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetMinDesiredHeight(220.f); // Grows when the text wraps in a small window.
	Size->SetContent(MakePanel(Tree, Box, FMargin(18.f, 14.f), bComingSoon ? Hex(12, 16, 18, 0.55f) : PanelFill, Edge, !bComingSoon));
	return Size;
}

UWidget* USquadLobbyWidget::BuildComingSoon(const FString& Title, const FString& Milestone, const FString& Body)
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, MakeSectionHeader(Tree, Title), FMargin(0.f, 0.f, 0.f, 12.f));
	UVerticalBox* Inner = Tree.ConstructWidget<UVerticalBox>();
	AddV(Inner, MakeTag(Tree, FString::Printf(TEXT("COMING IN %s"), *Milestone), Accent), FMargin(0.f, 0.f, 0.f, 10.f), HAlign_Left);
	AddV(Inner, Wrapped(MakeText(Tree, Body, EFont::Body, 13, TextLo)));
	AddV(Box, Sized(Tree, MakePanel(Tree, Inner, FMargin(20.f, 16.f)), 640.f), FMargin(0.f), HAlign_Left);
	return Box;
}

UWidget* USquadLobbyWidget::BuildProfileTab()
{
	UWidgetTree& Tree = *WidgetTree;
	USquadLobbySubsystem* L = Lobby();
	const FLobbyPlayer& Me = L->GetMe();
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	AddV(Box, MakeSectionHeader(Tree, TEXT("Profile")), FMargin(0.f, 0.f, 0.f, 12.f));
	UVerticalBox* Inner = Tree.ConstructWidget<UVerticalBox>();
	if (L->GetConnection() == ELobbyConnection::Online)
	{
		AddV(Inner, MakeText(Tree, Me.Name, EFont::Display, 30, TextHi));
		AddV(Inner, MakeText(Tree, Me.Rank.ToUpper(), EFont::Heading, 16, Accent));
		AddV(Inner, MakeText(Tree, FString::Printf(TEXT("ELO %04d"), Me.Elo), EFont::Numeric, 16, TextLo), FMargin(0.f, 4.f, 0.f, 14.f));
	}
	else
	{
		AddV(Inner, MakeText(Tree, TEXT("Sign in to see your profile."), EFont::Body, 13, TextLo), FMargin(0.f, 0.f, 0.f, 14.f));
	}
	AddV(Inner, MakeTag(Tree, TEXT("COMING IN M4"), Accent), FMargin(0.f, 0.f, 0.f, 8.f), HAlign_Left);
	AddV(Inner, Wrapped(MakeText(Tree, TEXT("Your ELO over time and your recent matches, each with its full after-action report."), EFont::Body, 13, TextLo)));
	AddV(Box, Sized(Tree, MakePanel(Tree, Inner, FMargin(20.f, 16.f)), 640.f), FMargin(0.f), HAlign_Left);
	return Box;
}

// ---------------------------------------------------------------- Settings (GDD §3.4.2)

UWidget* USquadLobbyWidget::Cycler(const FString& Label, const TArray<FString>& Options, int32& Index, UTextBlock*& OutValue)
{
	UWidgetTree& Tree = *WidgetTree;
	Index = FMath::Clamp(Index, 0, FMath::Max(0, Options.Num() - 1));
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	AddH(Row, Sized(Tree, MakeText(Tree, Label.ToUpper(), EFont::Label, 10, TextLo), 200.f));
	UTextBlock* Value = MakeText(Tree, Options.IsValidIndex(Index) ? Options[Index] : FString(), EFont::Heading, 14, TextHi, ETextJustify::Center);
	OutValue = Value;
	int32* IndexPtr = &Index;
	auto Step = [this, Options, IndexPtr, Value](int32 Delta)
	{
		if (Options.Num() == 0) { return; }
		*IndexPtr = (*IndexPtr + Delta + Options.Num()) % Options.Num();
		Value->SetText(FText::FromString(Options[*IndexPtr]));
	};
	AddH(Row, SmallButton(TEXT("<"), [Step]() { Step(-1); }, Accent));
	AddH(Row, Sized(Tree, Value, 200.f), false, FMargin(8.f, 0.f));
	AddH(Row, SmallButton(TEXT(">"), [Step]() { Step(1); }, Accent));
	return Row;
}

UWidget* USquadLobbyWidget::BuildSettingsTab()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();

	// ---- Video: read the current values.
	UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	const FIntPoint Current = S ? S->GetScreenResolution() : FIntPoint(1920, 1080);
	Resolutions.AddUnique(Current);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y; });
	TArray<FString> ResNames;
	for (const FIntPoint& R : Resolutions)
	{
		ResNames.Add(FString::Printf(TEXT("%d x %d"), R.X, R.Y));
	}
	ResolutionIndex = Resolutions.IndexOfByKey(Current);
	if (S)
	{
		const EWindowMode::Type Mode = S->GetFullscreenMode();
		WindowModeIndex = Mode == EWindowMode::Fullscreen ? 0 : Mode == EWindowMode::WindowedFullscreen ? 1 : 2;
		QualityIndex = FMath::Clamp(S->GetOverallScalabilityLevel(), 0, 3); // -1 (custom) shows as Low; Apply sets it.
		VSyncIndex = S->IsVSyncEnabled() ? 1 : 0;
		const float Limit = S->GetFrameRateLimit();
		FrameLimitIndex = 4;
		for (int32 i = 0; i < 4; ++i)
		{
			if (FMath::IsNearlyEqual(Limit, FrameLimits[i], 0.5f)) { FrameLimitIndex = i; }
		}
	}
	{
		UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
		AddV(V, MakeSectionHeader(Tree, TEXT("Video")), FMargin(0.f, 0.f, 0.f, 10.f));
		AddV(V, Cycler(TEXT("Window mode"), { WindowModes[0], WindowModes[1], WindowModes[2] }, WindowModeIndex, WindowModeText), FMargin(0.f, 3.f));
		AddV(V, Cycler(TEXT("Resolution"), ResNames, ResolutionIndex, ResolutionText), FMargin(0.f, 3.f));
		AddV(V, Cycler(TEXT("Quality"), { Qualities[0], Qualities[1], Qualities[2], Qualities[3] }, QualityIndex, QualityText), FMargin(0.f, 3.f));
		AddV(V, Cycler(TEXT("V-sync"), { TEXT("Off"), TEXT("On") }, VSyncIndex, VSyncText), FMargin(0.f, 3.f));
		AddV(V, Cycler(TEXT("Frame-rate limit"), { TEXT("30"), TEXT("60"), TEXT("120"), TEXT("144"), TEXT("Unlimited") }, FrameLimitIndex, FrameLimitText), FMargin(0.f, 3.f));
		AddV(V, ActionButton(TEXT("Apply"), [this]() { ApplyVideoSettings(); }, true), FMargin(0.f, 10.f, 0.f, 0.f), HAlign_Left);
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), 640.f), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
	}

	// ---- Audio: the same values as the in-match audio widget; applies at once.
	if (GConfig)
	{
		GConfig->GetFloat(AudioSection, TEXT("MasterVolume"), Volume, GGameUserSettingsIni);
		GConfig->GetBool(AudioSection, TEXT("bMuted"), bMuted, GGameUserSettingsIni);
	}
	{
		UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
		AddV(V, MakeSectionHeader(Tree, TEXT("Audio")), FMargin(0.f, 0.f, 0.f, 10.f));
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, Sized(Tree, MakeText(Tree, TEXT("MASTER VOLUME"), EFont::Label, 10, TextLo), 200.f));
		AddH(Row, SmallButton(TEXT("-"), [this]() { SetVolume(Volume - 0.1f, false); }, Accent));
		VolumeText = MakeText(Tree, TEXT(""), EFont::Numeric, 14, TextHi, ETextJustify::Center);
		AddH(Row, Sized(Tree, VolumeText, 200.f), false, FMargin(8.f, 0.f));
		AddH(Row, SmallButton(TEXT("+"), [this]() { SetVolume(Volume + 0.1f, false); }, Accent));
		UButton* Mute = SmallButton(TEXT("MUTE"), [this]() { SetVolume(Volume, !bMuted); }, Warn);
		AddH(Row, Mute, false, FMargin(14.f, 0.f, 0.f, 0.f));
		MuteText = Cast<UTextBlock>(Mute->GetContent());
		AddV(V, Row, FMargin(0.f, 3.f));
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), 640.f), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
		SetVolume(Volume, bMuted);
	}

	// ---- Account (development sign-in).
	{
		USquadLobbySubsystem* L = Lobby();
		UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
		AddV(V, MakeSectionHeader(Tree, TEXT("Account")), FMargin(0.f, 0.f, 0.f, 10.f));
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, Sized(Tree, MakeText(Tree, TEXT("PLAYER NAME"), EFont::Label, 10, TextLo), 200.f));
		AccountField = MakeTextField(Tree, TEXT("Name"));
		AccountField->SetText(FText::FromString(L ? L->GetSavedName() : FString()));
		AddH(Row, Sized(Tree, AccountField, 220.f));
		AddH(Row, ActionButton(TEXT("Sign in as"), [this]()
		{
			if (USquadLobbySubsystem* L2 = Lobby(); L2 && AccountField)
			{
				L2->SignIn(AccountField->GetText().ToString());
			}
		}), false, FMargin(10.f, 0.f, 0.f, 0.f));
		AddH(Row, ActionButton(TEXT("Sign out"), [this]() { if (USquadLobbySubsystem* L2 = Lobby()) { L2->SignOut(); } }), false, FMargin(8.f, 0.f, 0.f, 0.f));
		AddV(V, Row, FMargin(0.f, 3.f));
		AddV(V, MakeText(Tree, FString::Printf(TEXT("LOBBY SERVICE  %s"), L ? *L->GetLobbyUrl() : TEXT("")), EFont::Label, 8, TextFaint), FMargin(0.f, 8.f, 0.f, 0.f));
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), 640.f), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
	}

	// ---- Controls (GDD §13; read-only for now).
	{
		UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
		AddV(V, MakeSectionHeader(Tree, TEXT("Controls")), FMargin(0.f, 0.f, 0.f, 10.f));
		const TCHAR* Keys[][2] = {
			{ TEXT("W A S D / screen edge"), TEXT("Pan the camera") },
			{ TEXT("Q / E"), TEXT("Rotate the camera") },
			{ TEXT("Right drag"), TEXT("Drag the camera") },
			{ TEXT("Middle drag"), TEXT("Rotate the camera") },
			{ TEXT("Mouse wheel"), TEXT("Zoom") },
			{ TEXT("1 2 3 4 / left click"), TEXT("Select a soldier") },
			{ TEXT("Left drag"), TEXT("Box select") },
			{ TEXT("Left click"), TEXT("Move / attack") },
			{ TEXT("Right click"), TEXT("Context menu") },
			{ TEXT("C"), TEXT("Cycle stance") },
			{ TEXT("H"), TEXT("Hold fire") },
			{ TEXT("Tab"), TEXT("Loot & trade / loadout") },
			{ TEXT("M"), TEXT("Tactical map") },
			{ TEXT("Left Ctrl"), TEXT("Command wheel (hold) / ping (tap)") },
		};
		for (const auto& K : Keys)
		{
			UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
			AddH(Row, Sized(Tree, MakeText(Tree, FString(K[0]).ToUpper(), EFont::Label, 10, Accent), 220.f));
			AddH(Row, MakeText(Tree, K[1], EFont::Body, 12, TextLo), true);
			AddV(V, Row, FMargin(0.f, 2.f));
		}
		AddV(V, MakeText(Tree, TEXT("KEY REBINDING COMES LATER"), EFont::Label, 8, TextFaint), FMargin(0.f, 8.f, 0.f, 0.f));
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), 640.f), FMargin(0.f), HAlign_Left);
	}
	return Box;
}

void USquadLobbyWidget::ApplyVideoSettings()
{
	UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!S)
	{
		return;
	}
	const EWindowMode::Type Modes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
	S->SetFullscreenMode(Modes[FMath::Clamp(WindowModeIndex, 0, 2)]);
	if (Resolutions.IsValidIndex(ResolutionIndex))
	{
		S->SetScreenResolution(Resolutions[ResolutionIndex]);
	}
	S->SetOverallScalabilityLevel(FMath::Clamp(QualityIndex, 0, 3));
	S->SetVSyncEnabled(VSyncIndex == 1);
	S->SetFrameRateLimit(FrameLimits[FMath::Clamp(FrameLimitIndex, 0, 4)]);
	S->ApplySettings(/*bCheckForCommandLineOverrides*/ false); // Also saves GameUserSettings.ini.
	if (USquadLobbySubsystem* L = Lobby())
	{
		L->AddNotice(TEXT("Video settings applied."));
	}
}

void USquadLobbyWidget::SetVolume(float InVolume, bool bInMuted)
{
	Volume = FMath::Clamp(FMath::RoundToFloat(InVolume * 10.f) / 10.f, 0.f, 1.f);
	bMuted = bInMuted;
	if (GConfig)
	{
		GConfig->SetFloat(AudioSection, TEXT("MasterVolume"), Volume, GGameUserSettingsIni);
		GConfig->SetBool(AudioSection, TEXT("bMuted"), bMuted, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (UWorld* World = GetWorld())
	{
		if (FAudioDevice* Device = World->GetAudioDeviceRaw())
		{
			Device->SetTransientPrimaryVolume(bMuted ? 0.f : Volume);
		}
	}
	if (VolumeText)
	{
		VolumeText->SetText(FText::FromString(FString::Printf(TEXT("%03d%%"), FMath::RoundToInt(Volume * 100.f))));
		VolumeText->SetColorAndOpacity(FSlateColor(bMuted ? TextFaint : TextHi));
	}
	if (MuteText)
	{
		MuteText->SetText(FText::FromString(bMuted ? TEXT("UNMUTE") : TEXT("MUTE")));
	}
}
