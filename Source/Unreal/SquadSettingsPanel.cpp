#include "SquadSettingsPanel.h"

#include "SquadDeployWidget.h" // USquadUIAction
#include "SquadPlayerController.h"
#include "SquadUIStyle.h"
#include "AudioDevice.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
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
	constexpr float PanelWidth = 640.f;
	const TCHAR* const WindowModes[] = { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed") };
	const TCHAR* const Qualities[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	const float FrameLimits[] = { 30.f, 60.f, 120.f, 144.f, 0.f };
	const TCHAR* const AudioSection = TEXT("/Script/Unreal.SquadAudio"); // Shared with the in-match audio widget.
	const TCHAR* const ControlsSection = TEXT("/Script/Unreal.SquadControls");
	const TCHAR* const CameraSpeedKey = TEXT("CameraSpeed");
	constexpr float MinCameraSpeed = 0.5f;
	constexpr float MaxCameraSpeed = 2.f;

	float CachedCameraSpeed = -1.f; // < 0: not read from the ini yet.

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, bool bFill = false, const FMargin& Pad = FMargin(0.f))
	{
		UHorizontalBoxSlot* HSlot = Box->AddChildToHorizontalBox(Child);
		HSlot->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		HSlot->SetPadding(Pad);
		HSlot->SetVerticalAlignment(VAlign_Center);
		return HSlot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Pad = FMargin(0.f), EHorizontalAlignment HAlign = HAlign_Fill)
	{
		UVerticalBoxSlot* VSlot = Box->AddChildToVerticalBox(Child);
		VSlot->SetPadding(Pad);
		VSlot->SetHorizontalAlignment(HAlign);
		return VSlot;
	}

	UWidget* Sized(UWidgetTree& Tree, UWidget* Child, float Width)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetContent(Child);
		return Box;
	}

	UTextBlock* RowLabel(UWidgetTree& Tree, const FString& Label)
	{
		return MakeText(Tree, Label.ToUpper(), EFont::Label, 10, TextLo);
	}
}

float SquadSettings::GetCameraSpeed()
{
	if (CachedCameraSpeed < 0.f)
	{
		float Speed = 1.f;
		if (GConfig)
		{
			GConfig->GetFloat(ControlsSection, CameraSpeedKey, Speed, GGameUserSettingsIni);
		}
		CachedCameraSpeed = FMath::Clamp(Speed, MinCameraSpeed, MaxCameraSpeed);
	}
	return CachedCameraSpeed;
}

void SquadSettings::SetCameraSpeed(float Speed)
{
	CachedCameraSpeed = FMath::Clamp(FMath::RoundToFloat(Speed * 10.f) / 10.f, MinCameraSpeed, MaxCameraSpeed);
	if (GConfig)
	{
		GConfig->SetFloat(ControlsSection, CameraSpeedKey, CachedCameraSpeed, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

TSharedRef<SWidget> USquadSettingsPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UButton* USquadSettingsPanel::ActionButton(const FString& Label, TFunction<void()> Fn, bool bPrimary)
{
	UButton* Button = MakeButton(*WidgetTree, Label, nullptr, bPrimary);
	USquadUIAction* Action = NewObject<USquadUIAction>(this);
	Action->Fn = MoveTemp(Fn);
	Actions.Add(Action);
	Button->OnClicked.AddDynamic(Action, &USquadUIAction::Fire);
	return Button;
}

UButton* USquadSettingsPanel::SmallButton(const FString& Label, TFunction<void()> Fn, const FLinearColor& Color)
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

UWidget* USquadSettingsPanel::Cycler(const FString& Label, const TArray<FString>& Options, int32& Index, UTextBlock*& OutValue)
{
	UWidgetTree& Tree = *WidgetTree;
	Index = FMath::Clamp(Index, 0, FMath::Max(0, Options.Num() - 1));
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	AddH(Row, Sized(Tree, RowLabel(Tree, Label), 200.f));
	UTextBlock* Value = MakeText(Tree, Options.IsValidIndex(Index) ? Options[Index] : FString(), EFont::Heading, 14, TextHi, ETextJustify::Center);
	OutValue = Value;
	int32* IndexPtr = &Index;
	auto Step = [Options, IndexPtr, Value](int32 Delta)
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

void USquadSettingsPanel::BuildTree()
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	WidgetTree->RootWidget = Box;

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
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), PanelWidth), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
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
		AddH(Row, Sized(Tree, RowLabel(Tree, TEXT("Master volume")), 200.f));
		AddH(Row, SmallButton(TEXT("-"), [this]() { SetVolume(Volume - 0.1f, false); }, Accent));
		VolumeText = MakeText(Tree, TEXT(""), EFont::Numeric, 14, TextHi, ETextJustify::Center);
		AddH(Row, Sized(Tree, VolumeText, 200.f), false, FMargin(8.f, 0.f));
		AddH(Row, SmallButton(TEXT("+"), [this]() { SetVolume(Volume + 0.1f, false); }, Accent));
		UButton* Mute = SmallButton(TEXT("MUTE"), [this]() { SetVolume(Volume, !bMuted); }, Warn);
		AddH(Row, Mute, false, FMargin(14.f, 0.f, 0.f, 0.f));
		MuteText = Cast<UTextBlock>(Mute->GetContent());
		AddV(V, Row, FMargin(0.f, 3.f));
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), PanelWidth), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
		SetVolume(Volume, bMuted);
	}

	// ---- Camera: pan and rotate speed; applies at once.
	{
		UVerticalBox* V = Tree.ConstructWidget<UVerticalBox>();
		AddV(V, MakeSectionHeader(Tree, TEXT("Camera")), FMargin(0.f, 0.f, 0.f, 10.f));
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		AddH(Row, Sized(Tree, RowLabel(Tree, TEXT("Camera speed")), 200.f));
		AddH(Row, SmallButton(TEXT("-"), [this]() { SetCameraSpeed(SquadSettings::GetCameraSpeed() - 0.1f); }, Accent));
		CameraSpeedText = MakeText(Tree, TEXT(""), EFont::Numeric, 14, TextHi, ETextJustify::Center);
		AddH(Row, Sized(Tree, CameraSpeedText, 200.f), false, FMargin(8.f, 0.f));
		AddH(Row, SmallButton(TEXT("+"), [this]() { SetCameraSpeed(SquadSettings::GetCameraSpeed() + 0.1f); }, Accent));
		AddH(Row, SmallButton(TEXT("RESET"), [this]() { SetCameraSpeed(1.f); }, TextLo), false, FMargin(14.f, 0.f, 0.f, 0.f));
		AddV(V, Row, FMargin(0.f, 3.f));
		AddV(V, MakeText(Tree, TEXT("PANNING (KEYS AND SCREEN EDGE) AND ROTATING"), EFont::Label, 8, TextFaint), FMargin(0.f, 8.f, 0.f, 0.f));
		AddV(Box, Sized(Tree, MakePanel(Tree, V, FMargin(20.f, 14.f)), PanelWidth), FMargin(0.f, 0.f, 0.f, 14.f), HAlign_Left);
		SetCameraSpeed(SquadSettings::GetCameraSpeed());
	}
}

void USquadSettingsPanel::ApplyVideoSettings()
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
	if (OnNotice)
	{
		OnNotice(TEXT("Video settings applied."));
	}
}

void USquadSettingsPanel::SetVolume(float InVolume, bool bInMuted)
{
	Volume = FMath::Clamp(FMath::RoundToFloat(InVolume * 10.f) / 10.f, 0.f, 1.f);
	bMuted = bInMuted;
	if (GConfig)
	{
		GConfig->SetFloat(AudioSection, TEXT("MasterVolume"), Volume, GGameUserSettingsIni);
		GConfig->SetBool(AudioSection, TEXT("bMuted"), bMuted, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (ASquadPlayerController* PC = Cast<ASquadPlayerController>(GetOwningPlayer()))
	{
		PC->LoadAudioSettings(); // In a match: the HUD's audio widget follows, and the controller applies it.
	}
	else if (UWorld* World = GetWorld())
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

void USquadSettingsPanel::SetCameraSpeed(float Speed)
{
	SquadSettings::SetCameraSpeed(Speed);
	if (CameraSpeedText)
	{
		CameraSpeedText->SetText(FText::FromString(FString::Printf(TEXT("%.1fx"), SquadSettings::GetCameraSpeed())));
	}
}
