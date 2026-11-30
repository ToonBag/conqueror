#include "SquadMatchMenuWidget.h"

#include "SquadDeployWidget.h" // USquadUIAction
#include "SquadGameState.h"
#include "SquadHUD.h"
#include "SquadPlayerController.h"
#include "SquadSettingsPanel.h"
#include "SquadUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Containers/Ticker.h"
#include "Kismet/KismetSystemLibrary.h"

using namespace SquadUI;

DEFINE_LOG_CATEGORY_STATIC(LogSquadMatchMenu, Log, All);

namespace
{
	constexpr float MenuWidth = 420.f;

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Pad = FMargin(0.f), EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* VSlot = Box->AddChildToVerticalBox(Child);
		VSlot->SetPadding(Pad);
		VSlot->SetHorizontalAlignment(HAlign);
		return VSlot;
	}

	UWidget* Sized(UWidgetTree& Tree, UWidget* Child, float Width, float MaxHeight = 0.f)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		if (Width > 0.f) { Box->SetWidthOverride(Width); }
		if (MaxHeight > 0.f) { Box->SetMaxDesiredHeight(MaxHeight); }
		Box->SetContent(Child);
		return Box;
	}
}

TSharedRef<SWidget> USquadMatchMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

ASquadPlayerController* USquadMatchMenuWidget::GetSquadController() const
{
	return Cast<ASquadPlayerController>(GetOwningPlayer());
}

UWidget* USquadMatchMenuWidget::Button(const FString& Label, TFunction<void()> Fn, bool bPrimary)
{
	UButton* B = MakeButton(*WidgetTree, Label, nullptr, bPrimary);
	USquadUIAction* Action = NewObject<USquadUIAction>(this);
	Action->Fn = MoveTemp(Fn);
	Actions.Add(Action);
	B->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
	return B;
}

void USquadMatchMenuWidget::BuildTree()
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Root = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Root;

	// Backdrop: dims the battlefield and swallows clicks, so nothing behind the menu gets orders.
	UBorder* Dim = Tree.ConstructWidget<UBorder>();
	Dim->SetBrush(PanelBrush(Ink * FLinearColor(1.f, 1.f, 1.f, 0.55f), FLinearColor::Transparent, 0.f));
	Dim->SetVisibility(ESlateVisibility::Visible);
	UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
	DimSlot->SetHorizontalAlignment(HAlign_Fill);
	DimSlot->SetVerticalAlignment(VAlign_Fill);

	Content = Tree.ConstructWidget<UVerticalBox>();
	UOverlaySlot* CSlot = Root->AddChildToOverlay(Content);
	CSlot->SetHorizontalAlignment(HAlign_Center);
	CSlot->SetVerticalAlignment(VAlign_Center);
	ShowPage(Page);
}

void USquadMatchMenuWidget::ShowPage(EPage NewPage)
{
	Page = NewPage;
	if (!Content)
	{
		return;
	}
	Content->ClearChildren();
	Status = nullptr;
	UWidget* PageWidget = Page == EPage::Settings ? BuildSettingsPage() : Page == EPage::ConfirmQuit ? BuildConfirmPage() : BuildMainPage();
	AddV(Content, PageWidget, FMargin(0.f), HAlign_Center);
}

UWidget* USquadMatchMenuWidget::BuildMainPage()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
	AddV(V, MakeText(Tree, TEXT("MATCH MENU"), EFont::Heading, 22, TextHi), FMargin(0.f, 0.f, 0.f, 2.f));
	AddV(V, MakeText(Tree, TEXT("THE MATCH IS STILL RUNNING"), EFont::Label, 9, Warn), FMargin(0.f, 0.f, 0.f, 16.f));
	AddV(V, Button(TEXT("Return to game"), [this]() { CloseMenu(); }, true), FMargin(0.f, 4.f));
	AddV(V, Button(TEXT("Settings"), [this]() { ShowPage(EPage::Settings); }), FMargin(0.f, 4.f));
	AddV(V, Button(TEXT("Quit"), [this]() { ShowPage(EPage::ConfirmQuit); }), FMargin(0.f, 4.f));
	AddV(V, MakeText(Tree, TEXT("ESC  RETURN TO GAME"), EFont::Label, 8, TextFaint), FMargin(0.f, 12.f, 0.f, 0.f));
	return Sized(Tree, MakePanel(Tree, V, FMargin(28.f, 22.f), PanelFill, Edge, /*bAccentTop*/ true, /*bBlockClicks*/ true), MenuWidth);
}

UWidget* USquadMatchMenuWidget::BuildSettingsPage()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
	AddV(V, MakeText(Tree, TEXT("SETTINGS"), EFont::Heading, 22, TextHi), FMargin(0.f, 0.f, 0.f, 12.f));
	UScrollBox* Scroll = Tree.ConstructWidget<UScrollBox>();
	USquadSettingsPanel* Panel = CreateWidget<USquadSettingsPanel>(this, USquadSettingsPanel::StaticClass());
	Panel->OnNotice = [this](const FString& Msg)
	{
		if (Status)
		{
			Status->SetText(FText::FromString(Msg.ToUpper()));
		}
	};
	Scroll->AddChild(Panel);
	AddV(V, Sized(Tree, Scroll, 0.f, 640.f));
	Status = MakeText(Tree, TEXT(""), EFont::Label, 9, Good);
	AddV(V, Status, FMargin(0.f, 4.f, 0.f, 8.f));
	AddV(V, Button(TEXT("Back"), [this]() { ShowPage(EPage::Main); }), FMargin(0.f), HAlign_Left);
	return MakePanel(Tree, V, FMargin(24.f, 20.f), PanelFill, Edge, true, true);
}

UWidget* USquadMatchMenuWidget::BuildConfirmPage()
{
	UWidgetTree& Tree = *WidgetTree;
	const ASquadGameState* GS = GetWorld() ? GetWorld()->GetGameState<ASquadGameState>() : nullptr;
	const bool bOver = GS && GS->IsMatchOver();
	UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
	AddV(V, MakeText(Tree, TEXT("LEAVE THE MATCH?"), EFont::Heading, 22, bOver ? TextHi : Danger), FMargin(0.f, 0.f, 0.f, 10.f));
	UTextBlock* Body = MakeText(Tree, bOver
		? TEXT("The match is over. You can leave without abandoning your squad.")
		: TEXT("The match goes on without you. A bot takes command of your squad for the rest of the match, and you can't rejoin it."),
		EFont::Body, 14, TextLo);
	Body->SetAutoWrapText(true);
	AddV(V, Body, FMargin(0.f, 0.f, 0.f, 16.f));
	AddV(V, Button(TEXT("Leave to main menu"), [this]() { LeaveToMainMenu(); }, true), FMargin(0.f, 4.f));
	AddV(V, Button(TEXT("Quit to desktop"), [this]() { QuitToDesktop(); }), FMargin(0.f, 4.f));
	AddV(V, Button(TEXT("Stay in the match"), [this]() { ShowPage(EPage::Main); }), FMargin(0.f, 4.f));
	return Sized(Tree, MakePanel(Tree, V, FMargin(28.f, 22.f), PanelFill, Danger * FLinearColor(1.f, 1.f, 1.f, 0.5f), true, true), MenuWidth);
}

bool USquadMatchMenuWidget::HandleEscape()
{
	if (Page != EPage::Main)
	{
		ShowPage(EPage::Main);
		return true;
	}
	return false;
}

void USquadMatchMenuWidget::CloseMenu()
{
	if (ASquadPlayerController* PC = GetSquadController())
	{
		PC->SetMatchMenuOpen(false);
	}
}

void USquadMatchMenuWidget::LeaveToMainMenu()
{
	// GDD §13: leaving hands the squad to a bot on the server (ASquadGameMode::Logout).
	UE_LOG(LogSquadMatchMenu, Log, TEXT("Leaving the match for the main menu."));
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->ClientTravel(TEXT("/Game/Maps/MainMenu"), TRAVEL_Absolute);
	}
}

void USquadMatchMenuWidget::QuitToDesktop()
{
	UE_LOG(LogSquadMatchMenu, Log, TEXT("Quitting to the desktop from the match menu."));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, /*bIgnorePlatformRestrictions*/ false);
}

// Scripted tests: squad.MatchMenu open | close | main | settings | quit | escape | leave | desktop, on this machine's
// player. "demo [leave|desktop]" steps through the menu on its own once the player is in the match (open, settings,
// Esc back, quit warning, then leaves), 4 s a step, so a client started with -ExecCmds="squad.MatchMenu demo" tests it.
namespace
{
	ASquadPlayerController* FindLocalSquadPlayer(UWorld* World)
	{
		ASquadPlayerController* PC = World ? Cast<ASquadPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return PC && PC->IsLocalController() ? PC : nullptr;
	}

	void RunMenuCommand(UWorld* World, const FString& Cmd)
	{
		ASquadPlayerController* PC = FindLocalSquadPlayer(World);
		if (!PC)
		{
			UE_LOG(LogSquadMatchMenu, Warning, TEXT("squad.MatchMenu: no local squad player here."));
			return;
		}
		UE_LOG(LogSquadMatchMenu, Log, TEXT("squad.MatchMenu %s"), *Cmd);
		const ASquadHUD* HUD = Cast<ASquadHUD>(PC->GetHUD());
		USquadMatchMenuWidget* Menu = HUD ? HUD->GetMatchMenu() : nullptr;
		if (Cmd == TEXT("close"))
		{
			PC->SetMatchMenuOpen(false);
			return;
		}
		if (Cmd == TEXT("escape"))
		{
			if (!Menu || !Menu->HandleEscape())
			{
				PC->SetMatchMenuOpen(false);
			}
			return;
		}
		PC->SetMatchMenuOpen(true);
		if (!Menu)
		{
			return; // Opened: the HUD builds it next frame.
		}
		if (Cmd == TEXT("main")) { Menu->ShowPage(USquadMatchMenuWidget::EPage::Main); }
		else if (Cmd == TEXT("settings")) { Menu->ShowPage(USquadMatchMenuWidget::EPage::Settings); }
		else if (Cmd == TEXT("quit")) { Menu->ShowPage(USquadMatchMenuWidget::EPage::ConfirmQuit); }
		else if (Cmd == TEXT("leave")) { Menu->LeaveToMainMenu(); }
		else if (Cmd == TEXT("desktop")) { Menu->QuitToDesktop(); }
	}

	UWorld* FindGameWorld()
	{
		if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
				{
					return Context.World();
				}
			}
		}
		return nullptr;
	}

	void StartMenuDemo(const FString& Final)
	{
		const TArray<FString> Steps = { TEXT("open"), TEXT("settings"), TEXT("escape"), TEXT("quit"), Final };
		TSharedRef<int32> Next = MakeShared<int32>(0);
		TSharedRef<double> StartTime = MakeShared<double>(-1.0);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Steps, Next, StartTime](float)
		{
			UWorld* World = FindGameWorld();
			ASquadPlayerController* PC = FindLocalSquadPlayer(World);
			if (!PC || !PC->GetHUD() || World->GetNetMode() != NM_Client)
			{
				return true; // Still joining.
			}
			const double Now = FPlatformTime::Seconds();
			if (*StartTime < 0.0)
			{
				*StartTime = Now + 5.0; // Let the HUD settle first.
			}
			if (Now >= *StartTime + 4.0 * *Next)
			{
				RunMenuCommand(World, Steps[(*Next)++]);
			}
			return *Next < Steps.Num();
		}), 0.1f);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GSquadMatchMenuCommand(
	TEXT("squad.MatchMenu"),
	TEXT("In-match menu for tests: open | close | main | settings | quit | escape | leave | desktop | demo [leave|desktop]."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const FString Cmd = Args.Num() > 0 ? Args[0].ToLower() : FString(TEXT("open"));
		if (Cmd == TEXT("demo"))
		{
			StartMenuDemo(Args.Num() > 1 ? Args[1].ToLower() : FString(TEXT("leave")));
			return;
		}
		RunMenuCommand(World, Cmd);
	}));
