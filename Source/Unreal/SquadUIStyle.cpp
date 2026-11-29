#include "SquadUIStyle.h"

#include "MapZoneColors.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"

namespace SquadUI
{
	FLinearColor TeamColor(ESquadTeam Team)
	{
		return MapZoneColors::ForTeam(Team);
	}

	FLinearColor TeamText(ESquadTeam Team)
	{
		// The map colours are saturated for the ground; lift them towards white so they read on dark panels.
		return FMath::Lerp(TeamColor(Team), FLinearColor::White, 0.38f);
	}

	FSlateFontInfo Font(EFont Kind, int32 Size)
	{
		// Engine Roboto faces for now (always staged). TODO (GDD §13.4): a licensed WW2 stencil / typewriter face.
		FSlateFontInfo Info;
		switch (Kind)
		{
		case EFont::Display:
			Info = FCoreStyle::GetDefaultFontStyle("Black", Size);
			Info.LetterSpacing = 260;
			break;
		case EFont::Heading:
			Info = FCoreStyle::GetDefaultFontStyle("BoldCondensed", Size);
			Info.LetterSpacing = 160;
			break;
		case EFont::Label:
			Info = FCoreStyle::GetDefaultFontStyle("Bold", Size);
			Info.LetterSpacing = 200;
			break;
		case EFont::Numeric:
			Info = FCoreStyle::GetDefaultFontStyle("BoldCondensed", Size);
			Info.LetterSpacing = 40;
			break;
		default:
			Info = FCoreStyle::GetDefaultFontStyle("Regular", Size);
			break;
		}
		return Info;
	}

	FSlateBrush PanelBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(1.f, 1.f, 1.f, 1.f), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	UTextBlock* MakeText(UWidgetTree& Tree, const FString& Str, EFont Kind, int32 Size, const FLinearColor& Color, ETextJustify::Type Justify)
	{
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Str));
		Text->SetFont(Font(Kind, Size));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetJustification(Justify);
		if (Kind == EFont::Display || Kind == EFont::Heading)
		{
			Text->SetShadowOffset(FVector2D(0.f, 2.f));
			Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f));
		}
		return Text;
	}

	UBorder* MakePanel(UWidgetTree& Tree, UWidget* Child, const FMargin& Padding, const FLinearColor& Fill, const FLinearColor& Outline)
	{
		UBorder* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrush(PanelBrush(Fill, Outline));
		Border->SetPadding(Padding);
		if (Child)
		{
			Border->SetContent(Child);
		}
		return Border;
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
		if (UHorizontalBoxSlot* Tick = Row->AddChildToHorizontalBox(MakeBar(Tree, Brass, 4.f, 14.f)))
		{
			Tick->SetVerticalAlignment(VAlign_Center);
			Tick->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}
		if (UHorizontalBoxSlot* Label = Row->AddChildToHorizontalBox(MakeText(Tree, Title.ToUpper(), EFont::Heading, 15, Brass)))
		{
			Label->SetVerticalAlignment(VAlign_Center);
			Label->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
		}
		if (UHorizontalBoxSlot* Rule = Row->AddChildToHorizontalBox(MakeBar(Tree, Edge, 0.f, 1.f)))
		{
			Rule->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Rule->SetVerticalAlignment(VAlign_Center);
		}
		return Row;
	}

	UButton* MakeButton(UWidgetTree& Tree, const FString& Label, UTextBlock** OutLabel)
	{
		UButton* Button = Tree.ConstructWidget<UButton>();
		FButtonStyle Style;
		Style.SetNormal(PanelBrush(PanelFill, Edge));
		Style.SetHovered(PanelBrush(PanelRaised, Brass));
		Style.SetPressed(PanelBrush(Ink, Brass));
		Style.SetNormalPadding(FMargin(18.f, 8.f));
		Style.SetPressedPadding(FMargin(18.f, 9.f, 18.f, 7.f));
		Button->SetStyle(Style);
		UTextBlock* Text = MakeText(Tree, Label.ToUpper(), EFont::Label, 12, Paper, ETextJustify::Center);
		Button->SetContent(Text);
		if (OutLabel)
		{
			*OutLabel = Text;
		}
		return Button;
	}
}
