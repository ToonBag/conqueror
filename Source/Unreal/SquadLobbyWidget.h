#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SquadLobbyWidget.generated.h"

class UButton;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class UWidget;
class USquadLobbySubsystem;
class USquadUIAction;

/**
 * The main menu / lobby hub (GDD §3.1), built in C++ on the SquadUI style kit:
 *  - top bar: title, tabs (PLAY, SOCIAL, REGIMENT, PROFILE, LEADERBOARDS, SETTINGS), the player's chip;
 *  - PLAY: a card per mode (Opens, Ranked, Regiment, Practice, Custom) and a what's-new panel;
 *  - SETTINGS (§3.4.2): video, audio, account, controls;
 *  - party panel on the right (§3.4): members, invite, leave, kick, invites to accept or decline;
 *  - queue bar at the bottom while searching (§3.4.1), notices top right, the sign-in panel when signed out.
 * Tabs for later milestones say what's coming. State comes from USquadLobbySubsystem; dynamic parts rebuild when
 * its revision changes.
 */
UCLASS()
class UNREAL_API USquadLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	enum class ETab : uint8 { Play, Social, Regiment, Profile, Leaderboards, Settings, Count };

	void BuildTree();
	UWidget* BuildTopBar();
	UWidget* BuildPartyPanel();
	UWidget* BuildQueueBar();
	UWidget* BuildSignIn();

	void SetTab(ETab Tab);
	/** Rebuilds what depends on lobby state: chip, party, invites, PLAY cards, queue bar, sign-in panel. */
	void Refresh();
	void RefreshPartyList();
	void RefreshInvites();
	void RefreshToasts();
	void RebuildContent();
	UWidget* BuildPlayTab();
	UWidget* BuildModeCard(const FString& Title, const FString& Format, const FString& Body, const FString& Mode, bool bAvailable, const FString& Why);
	UWidget* BuildSettingsTab();
	UWidget* BuildComingSoon(const FString& Title, const FString& Milestone, const FString& Body);
	UWidget* BuildProfileTab();

	/** A button that runs Fn (kept alive in Actions). */
	UButton* ActionButton(const FString& Label, TFunction<void()> Fn, bool bPrimary = false, bool bEnabled = true);
	/** A small square button (kick, accept). */
	UButton* SmallButton(const FString& Label, TFunction<void()> Fn, const FLinearColor& Color);
	/** "<  value  >" row for a setting with a fixed list of options. */
	UWidget* Cycler(const FString& Label, const TArray<FString>& Options, int32& Index, UTextBlock*& OutValue);
	void ApplyVideoSettings();
	void SetVolume(float Volume, bool bMuted);

	USquadLobbySubsystem* Lobby() const;

	ETab ActiveTab = ETab::Play;
	int32 LastRevision = -1;
	FString LastToastKey;
	FString LastContentKey;

	UPROPERTY() TArray<TObjectPtr<USquadUIAction>> Actions;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TabLabels;
	UPROPERTY() TArray<TObjectPtr<UWidget>> TabBars;
	UPROPERTY() TObjectPtr<UTextBlock> ChipName;
	UPROPERTY() TObjectPtr<UTextBlock> ChipRank;
	UPROPERTY() TObjectPtr<UTextBlock> ChipStatus;
	UPROPERTY() TObjectPtr<UVerticalBox> ContentBox;
	UPROPERTY() TObjectPtr<UVerticalBox> PartyList;
	UPROPERTY() TObjectPtr<UTextBlock> PartyCount;
	UPROPERTY() TObjectPtr<UWidget> InviteRow;
	UPROPERTY() TObjectPtr<UEditableTextBox> InviteField;
	UPROPERTY() TObjectPtr<UWidget> LeaveButton;
	UPROPERTY() TObjectPtr<UVerticalBox> InvitesBox;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> InviteTimers;
	UPROPERTY() TObjectPtr<UWidget> QueueBar;
	UPROPERTY() TObjectPtr<UTextBlock> QueueTitle;
	UPROPERTY() TObjectPtr<UTextBlock> QueueTimer;
	UPROPERTY() TObjectPtr<UTextBlock> QueueState;
	UPROPERTY() TObjectPtr<UWidget> QueueCancel;
	UPROPERTY() TObjectPtr<UVerticalBox> ToastBox;
	UPROPERTY() TObjectPtr<UWidget> SignInPanel;
	UPROPERTY() TObjectPtr<UEditableTextBox> SignInField;
	UPROPERTY() TObjectPtr<UTextBlock> SignInStatus;
	UPROPERTY() TObjectPtr<UEditableTextBox> AccountField;

	// SETTINGS tab state (applied with APPLY; audio applies at once).
	TArray<FIntPoint> Resolutions;
	int32 WindowModeIndex = 0;
	int32 ResolutionIndex = 0;
	int32 QualityIndex = 3;
	int32 VSyncIndex = 0;
	int32 FrameLimitIndex = 1;
	float Volume = 1.f;
	bool bMuted = false;
	UPROPERTY() TObjectPtr<UTextBlock> VolumeText;
	UPROPERTY() TObjectPtr<UTextBlock> MuteText;
	UTextBlock* WindowModeText = nullptr;
	UTextBlock* ResolutionText = nullptr;
	UTextBlock* QualityText = nullptr;
	UTextBlock* VSyncText = nullptr;
	UTextBlock* FrameLimitText = nullptr;
};
