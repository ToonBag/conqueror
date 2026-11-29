#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/SlateWrapperTypes.h"
#include "SupplyTypes.h"
#include "SquadDeployWidget.generated.h"

class ASquadPlayerController;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UBorder;
class UButton;

/** A button callback with its own arguments (UMG's OnClicked takes no parameters). */
UCLASS()
class UNREAL_API USquadUIAction : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> Fn;

	UFUNCTION()
	void Fire() { if (Fn) { Fn(); } }
};

/**
 * Pre-deployment screen (GDD §10.7), built in C++ with the SquadUI style kit:
 *  - top banner: time left, ready count per team, READY / NOT READY, and a hint for the player's role;
 *  - the last seconds' central countdown ("DEPLOYING IN 5");
 *  - SUPPLY panel (left): the team pool and every squad's share; the CO / XO hand items out with + / -;
 *  - LOADOUT panel (right, Tab): this player's squad stash and soldiers; fit items, take them off, return them.
 * Lists rebuild whenever the replicated state they show changes. ASquadHUD shows it during the phase.
 */
UCLASS()
class UNREAL_API USquadDeployWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Init(ASquadPlayerController& InPC) { PC = &InPC; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void RebuildSupply();
	void RebuildLoadout();
	/** A text fingerprint of everything the lists show; they rebuild when it changes. */
	FString MakeSignature() const;

	UButton* SmallButton(const FString& Label, TFunction<void()> Fn, bool bEnabled = true);
	/** Panel background that keeps clicks from falling through to the battlefield. */
	UBorder* SolidPanel(UWidget* Child, const FMargin& InPadding);

	UFUNCTION()
	FEventReply SwallowClick(FGeometry Geometry, const FPointerEvent& MouseEvent);

	UFUNCTION()
	void OnReadyClicked();

	TWeakObjectPtr<ASquadPlayerController> PC;

	UPROPERTY() TObjectPtr<UTextBlock> TimerText;
	UPROPERTY() TObjectPtr<UTextBlock> AlliedReadyText;
	UPROPERTY() TObjectPtr<UTextBlock> AxisReadyText;
	UPROPERTY() TObjectPtr<UTextBlock> ReadyLabel;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;
	UPROPERTY() TObjectPtr<UTextBlock> CountdownText;
	UPROPERTY() TObjectPtr<UWidget> CountdownBox;
	UPROPERTY() TObjectPtr<UVerticalBox> SupplyList;
	UPROPERTY() TObjectPtr<UVerticalBox> LoadoutList;
	UPROPERTY() TObjectPtr<UWidget> LoadoutPanel;
	UPROPERTY() TObjectPtr<UWidget> SupplyPanel;
	UPROPERTY() TArray<TObjectPtr<USquadUIAction>> Actions;

	FString LastSignature;
	bool bAutoOpenedMap = false;
	float Age = 0.f;
};
