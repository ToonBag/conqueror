#include "SquadUIStyle.h"

#include "MapZoneColors.h"
#include "SquadHUDPaint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UObject/Package.h"

namespace
{
	/** A runtime font asset built from .ttf files in Content/UI/Fonts (no editor import; staged with the build). */
	UFont* MakeRuntimeFont(const TCHAR* Name, std::initializer_list<TPair<FName, const TCHAR*>> Faces)
	{
		const FString Dir = FPaths::ProjectContentDir() / TEXT("UI/Fonts");
		UFont* Font = nullptr;
		for (const TPair<FName, const TCHAR*>& Face : Faces)
		{
			const FString File = Dir / Face.Value;
			if (!IFileManager::Get().FileExists(*File))
			{
				UE_LOG(LogTemp, Warning, TEXT("SquadUI: font file %s is missing; using the engine font."), *File);
				return nullptr;
			}
			if (!Font)
			{
				Font = NewObject<UFont>(GetTransientPackage(), Name);
				Font->FontCacheType = EFontCacheType::Runtime;
			}
			Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Add(FTypefaceEntry(Face.Key, File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad));
		}
		if (Font)
		{
			Font->AddToRoot(); // Lives for the whole session, like engine fonts.
		}
		return Font;
	}
}

namespace SquadUI
{
	FLinearColor TeamColor(ESquadTeam Team)
	{
		return MapZoneColors::ForTeam(Team);
	}

	FLinearColor TeamText(ESquadTeam Team)
	{
		return Team == ESquadTeam::Axis ? Hex(255, 138, 122) : Hex(127, 176, 255);
	}

	UFont* FontAsset(bool bMono)
	{
		static UFont* Words = MakeRuntimeFont(TEXT("SquadUI_Rajdhani"),
			{ { FName("Medium"), TEXT("Rajdhani-Medium.ttf") }, { FName("SemiBold"), TEXT("Rajdhani-SemiBold.ttf") }, { FName("Bold"), TEXT("Rajdhani-Bold.ttf") } });
		static UFont* Mono = MakeRuntimeFont(TEXT("SquadUI_PlexMono"),
			{ { FName("Medium"), TEXT("IBMPlexMono-Medium.ttf") }, { FName("SemiBold"), TEXT("IBMPlexMono-SemiBold.ttf") } });
		return bMono && Mono ? Mono : Words;
	}

	FSlateFontInfo Font(EFont Kind, float Size)
	{
		UFont* Words = FontAsset(false);
		UFont* Mono = FontAsset(true);
		if (!Words)
		{
			// Fallback: the engine's Roboto (as before the font files existed).
			static const FName Faces[] = { "Black", "BoldCondensed", "Bold", "Regular", "BoldCondensed" };
			return FCoreStyle::GetDefaultFontStyle(Faces[static_cast<int32>(Kind)], FMath::RoundToInt(Size));
		}
		// Rajdhani has a small x-height: it is drawn larger to read like the Roboto sizes the screens were laid out in.
		constexpr float WordScale = 1.22f;
		FSlateFontInfo Info;
		switch (Kind)
		{
		case EFont::Display: Info = FSlateFontInfo(Words, Size * WordScale, FName("Bold")); Info.LetterSpacing = 180; break;
		case EFont::Heading: Info = FSlateFontInfo(Words, Size * WordScale, FName("Bold")); Info.LetterSpacing = 90; break;
		case EFont::Label:   Info = FSlateFontInfo(Words, Size * WordScale, FName("SemiBold")); Info.LetterSpacing = 140; break;
		case EFont::Numeric: Info = FSlateFontInfo(Mono, Size, FName("SemiBold")); break;
		default:             Info = FSlateFontInfo(Words, Size * WordScale, FName("Medium")); Info.LetterSpacing = 20; break;
		}
		return Info;
	}

	FSlateBrush PanelBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(0.f, 0.f, 0.f, 0.f), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	UTextBlock* MakeText(UWidgetTree& Tree, const FString& Str, EFont Kind, float Size, const FLinearColor& Color, ETextJustify::Type Justify)
	{
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Str));
		Text->SetFont(Font(Kind, Size));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(Justify);
		if (Kind == EFont::Display)
		{
			Text->SetShadowOffset(FVector2D(0.f, 2.f));
			Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.55f));
		}
		return Text;
	}

	UWidget* MakePanel(UWidgetTree& Tree, UWidget* Child, const FMargin& Padding, const FLinearColor& Fill, const FLinearColor& Outline,
		bool bAccentTop, bool bBlockClicks)
	{
		UOverlay* Root = Tree.ConstructWidget<UOverlay>();
		USquadGlassPanel* Glass = Tree.ConstructWidget<USquadGlassPanel>(USquadGlassPanel::StaticClass());
		Glass->Fill = Fill;
		Glass->Outline = Outline;
		Glass->bAccentTop = bAccentTop;
		Glass->bBlockClicks = bBlockClicks;
		Glass->SetVisibility(bBlockClicks ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
		UOverlaySlot* BackSlot = Root->AddChildToOverlay(Glass);
		BackSlot->SetHorizontalAlignment(HAlign_Fill);
		BackSlot->SetVerticalAlignment(VAlign_Fill);

		UBorder* Content = Tree.ConstructWidget<UBorder>();
		FSlateBrush None;
		None.DrawAs = ESlateBrushDrawType::NoDrawType;
		Content->SetBrush(None);
		Content->SetPadding(Padding);
		if (Child)
		{
			Content->SetContent(Child);
		}
		UOverlaySlot* ContentSlot = Root->AddChildToOverlay(Content);
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);
		return Root;
	}

	UWidget* MakeBar(UWidgetTree& Tree, const FLinearColor& Color, float Width, float Height)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		if (Width > 0.f)
		{
			Box->SetWidthOverride(Width);
		}
		Box->SetHeightOverride(Height);
		UBorder* Fill = Tree.ConstructWidget<UBorder>();
		FSlateBrush Brush;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		Fill->SetBrush(Brush);
		Fill->SetBrushColor(Color);
		Fill->SetPadding(FMargin(0.f));
		Box->SetContent(Fill);
		return Box;
	}

	UWidget* MakeSectionHeader(UWidgetTree& Tree, const FString& Title)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		if (UHorizontalBoxSlot* Tick = Row->AddChildToHorizontalBox(MakeBar(Tree, Accent, 3.f, 14.f)))
		{
			Tick->SetVerticalAlignment(VAlign_Center);
			Tick->SetPadding(FMargin(0.f, 0.f, 9.f, 0.f));
		}
		if (UHorizontalBoxSlot* Label = Row->AddChildToHorizontalBox(MakeText(Tree, Title.ToUpper(), EFont::Heading, 13, TextHi)))
		{
			Label->SetVerticalAlignment(VAlign_Center);
			Label->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}
		if (UHorizontalBoxSlot* Rule = Row->AddChildToHorizontalBox(MakeBar(Tree, Edge, 0.f, 1.f)))
		{
			Rule->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Rule->SetVerticalAlignment(VAlign_Center);
		}
		return Row;
	}

	UButton* MakeButton(UWidgetTree& Tree, const FString& Label, UTextBlock** OutLabel, bool bPrimary)
	{
		UButton* Button = Tree.ConstructWidget<UButton>();
		FButtonStyle Style;
		if (bPrimary)
		{
			Style.SetNormal(PanelBrush(Accent, Accent));
			Style.SetHovered(PanelBrush(Hex(255, 200, 96), Hex(255, 214, 130)));
			Style.SetPressed(PanelBrush(Hex(200, 140, 40), Accent));
		}
		else
		{
			Style.SetNormal(PanelBrush(Hex(240, 178, 60, 0.10f), Hex(240, 178, 60, 0.55f)));
			Style.SetHovered(PanelBrush(Hex(240, 178, 60, 0.24f), Accent));
			Style.SetPressed(PanelBrush(Hex(240, 178, 60, 0.36f), Accent));
		}
		Style.SetDisabled(PanelBrush(FLinearColor(0.f, 0.f, 0.f, 0.25f), Edge));
		Style.SetNormalPadding(FMargin(18.f, 6.f));
		Style.SetPressedPadding(FMargin(18.f, 7.f, 18.f, 5.f));
		Button->SetStyle(Style);
		UTextBlock* Text = MakeText(Tree, Label.ToUpper(), EFont::Label, 11, bPrimary ? Hex(18, 22, 24) : Accent, ETextJustify::Center);
		Button->SetContent(Text);
		if (OutLabel)
		{
			*OutLabel = Text;
		}
		return Button;
	}

	UEditableTextBox* MakeTextField(UWidgetTree& Tree, const FString& Hint)
	{
		UEditableTextBox* Field = Tree.ConstructWidget<UEditableTextBox>();
		FEditableTextBoxStyle Style;
		Style.SetBackgroundImageNormal(PanelBrush(Hex(5, 8, 10, 0.75f), Edge));
		Style.SetBackgroundImageHovered(PanelBrush(Hex(5, 8, 10, 0.85f), Hex(240, 178, 60, 0.55f)));
		Style.SetBackgroundImageFocused(PanelBrush(Hex(5, 8, 10, 0.9f), Accent));
		Style.SetBackgroundImageReadOnly(PanelBrush(Hex(5, 8, 10, 0.4f), Edge));
		Style.SetFont(Font(EFont::Body, 12));
		Style.SetForegroundColor(FSlateColor(TextHi));
		Style.SetFocusedForegroundColor(FSlateColor(TextHi));
		Style.SetBackgroundColor(FSlateColor(FLinearColor::White));
		Style.SetPadding(FMargin(10.f, 6.f));
		Field->SetWidgetStyle(Style);
		Field->SetHintText(FText::FromString(Hint));
		return Field;
	}

	UWidget* MakeTag(UWidgetTree& Tree, const FString& Str, const FLinearColor& Color)
	{
		UBorder* Tag = Tree.ConstructWidget<UBorder>();
		FLinearColor Tint = Color;
		Tint.A = 0.18f;
		Tag->SetBrush(PanelBrush(Tint, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f));
		Tag->SetPadding(FMargin(6.f, 1.f));
		Tag->SetContent(MakeText(Tree, Str, EFont::Label, 8, Color, ETextJustify::Center));
		return Tag;
	}
}

int32 USquadGlassPanel::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const FVector2D Size = FVector2D(AllottedGeometry.GetLocalSize());
	const FSquadHUDPainter P(OutDrawElements, AllottedGeometry, LayerId + 1);
	P.Glass(0.f, 0.f, Size.X, Size.Y, Fill, Outline, SquadUI::ChamferFor(Size.Y), bAccentTop);
	return LayerId + 3;
}

FReply USquadGlassPanel::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return bBlockClicks ? FReply::Handled() : FReply::Unhandled();
}
