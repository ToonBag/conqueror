#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SquadMatchMenuWidget.generated.h"

class UTextBlock;
class UVerticalBox;
class UWidget;
class USquadUIAction;
class ASquadPlayerController;

/**
 * The in-match menu (GDD §13, §13.4), opened with Esc: RETURN TO GAME, SETTINGS (the shared settings panel,
 * §3.4.2) and QUIT, which first warns that leaving hands the squad to a bot, then offers the main menu or the
 * desktop. The match keeps running underneath (multiplayer: no pause). Built in C++ on the SquadUI style kit.
 */
UCLASS()
class UNREAL_API USquadMatchMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	enum class EPage : uint8 { Main, Settings, ConfirmQuit };

	/** Esc: back to the main page from a sub-page (true), or false on the main page (the caller closes the menu). */
	bool HandleEscape();
	EPage GetPage() const { return Page; }
	void ShowPage(EPage NewPage);

	/** Leaves the match for the main menu, or quits the game (the server hands the squad to a bot). */
	void LeaveToMainMenu();
	void QuitToDesktop();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	UWidget* BuildMainPage();
	UWidget* BuildSettingsPage();
	UWidget* BuildConfirmPage();
	UWidget* Button(const FString& Label, TFunction<void()> Fn, bool bPrimary = false);
	ASquadPlayerController* GetSquadController() const;
	void CloseMenu();

	EPage Page = EPage::Main;
	UPROPERTY() TArray<TObjectPtr<USquadUIAction>> Actions;
	UPROPERTY() TObjectPtr<UVerticalBox> Content;
	UPROPERTY() TObjectPtr<UTextBlock> Status;
};
