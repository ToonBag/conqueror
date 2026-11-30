#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SquadSettingsPanel.generated.h"

class UButton;
class UTextBlock;
class UWidget;
class USquadUIAction;

/** Local player settings kept in GameUserSettings.ini that gameplay code reads (GDD §3.4.2). */
namespace SquadSettings
{
	/** Camera speed multiplier for panning (keys and screen edge) and rotating, 0.5-2.0 (default 1). */
	UNREAL_API float GetCameraSpeed();
	UNREAL_API void SetCameraSpeed(float Speed);
}

/**
 * The settings sections shared by the main menu's SETTINGS tab and the in-match menu (GDD §3.4.2, §13.4):
 * Video (applied with APPLY), Audio and Camera (applied at once). Built in C++ on the SquadUI style kit; each
 * section is a 640-wide glass panel. The host adds its own sections around it (the lobby: account, controls).
 */
UCLASS()
class UNREAL_API USquadSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called with a short confirmation ("Video settings applied.") for the host to show. */
	TFunction<void(const FString&)> OnNotice;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	UButton* ActionButton(const FString& Label, TFunction<void()> Fn, bool bPrimary = false);
	UButton* SmallButton(const FString& Label, TFunction<void()> Fn, const FLinearColor& Color);
	/** "<  value  >" row for a setting with a fixed list of options. */
	UWidget* Cycler(const FString& Label, const TArray<FString>& Options, int32& Index, UTextBlock*& OutValue);
	void ApplyVideoSettings();
	void SetVolume(float Volume, bool bMuted);
	void SetCameraSpeed(float Speed);

	UPROPERTY() TArray<TObjectPtr<USquadUIAction>> Actions;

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
	UPROPERTY() TObjectPtr<UTextBlock> CameraSpeedText;
	UTextBlock* WindowModeText = nullptr;
	UTextBlock* ResolutionText = nullptr;
	UTextBlock* QualityText = nullptr;
	UTextBlock* VSyncText = nullptr;
	UTextBlock* FrameLimitText = nullptr;
};
