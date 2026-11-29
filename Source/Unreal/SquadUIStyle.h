#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Layout/Margin.h"
#include "Types/SlateEnums.h"
#include "SquadTypes.h"

class UWidgetTree;
class UWidget;
class UTextBlock;
class UBorder;
class UButton;

/**
 * The in-game UI style kit (GDD §13.4): one palette, one set of fonts and builders for the common pieces, so every
 * UMG screen looks like part of one game. The look is a WW2 field report: dark olive-black panels with thin brass
 * edges, condensed stencil-style headings in spaced capitals, warm paper-white text, team colours as accents.
 *
 * Widgets are built in C++ (no Blueprint assets), so change the look here, not per screen.
 */
namespace SquadUI
{
	// ---- Palette.
	/** Near-black olive: full-screen backdrops. */
	inline const FLinearColor Ink(0.012f, 0.014f, 0.010f, 1.f);
	/** Panel fill (slightly see-through). */
	inline const FLinearColor PanelFill(0.030f, 0.034f, 0.026f, 0.92f);
	/** A raised row or hovered button. */
	inline const FLinearColor PanelRaised(0.060f, 0.066f, 0.048f, 0.95f);
	/** Thin panel edges. */
	inline const FLinearColor Edge(0.42f, 0.36f, 0.20f, 0.55f);
	/** Main text: warm paper white. */
	inline const FLinearColor Paper(0.92f, 0.89f, 0.80f, 1.f);
	/** Secondary text. */
	inline const FLinearColor PaperDim(0.62f, 0.60f, 0.53f, 1.f);
	/** Labels, column heads, fine print. */
	inline const FLinearColor Muted(0.40f, 0.40f, 0.35f, 1.f);
	/** Accent: brass (headings, highlights, victory). */
	inline const FLinearColor Brass(0.95f, 0.76f, 0.36f, 1.f);
	/** Accent: olive drab. */
	inline const FLinearColor Olive(0.47f, 0.52f, 0.30f, 1.f);
	/** Defeat / warnings. */
	inline const FLinearColor Alarm(0.93f, 0.30f, 0.24f, 1.f);

	/** Team colour, brightened for text on dark panels. */
	FLinearColor TeamText(ESquadTeam Team);
	/** Team colour at full strength (bars, stripes, graph lines). */
	FLinearColor TeamColor(ESquadTeam Team);
	inline const TCHAR* TeamName(ESquadTeam Team) { return Team == ESquadTeam::Axis ? TEXT("AXIS") : TEXT("ALLIES"); }

	// ---- Fonts.
	enum class EFont : uint8
	{
		/** Huge result titles: heavy, widely spaced. */
		Display,
		/** Section and panel headings: condensed bold, spaced capitals. */
		Heading,
		/** Small spaced capitals: column heads, tags. */
		Label,
		/** Running text. */
		Body,
		/** Numbers in tables and scores. */
		Numeric
	};
	FSlateFontInfo Font(EFont Kind, int32 Size);

	// ---- Brushes.
	/** Flat fill with a thin square outline. */
	FSlateBrush PanelBrush(const FLinearColor& Fill, const FLinearColor& Outline = Edge, float OutlineWidth = 1.f);

	// ---- Builders. Each constructs into Tree and returns the new widget.
	UTextBlock* MakeText(UWidgetTree& Tree, const FString& Str, EFont Kind, int32 Size, const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Left);
	/** A framed panel around Child. */
	UBorder* MakePanel(UWidgetTree& Tree, UWidget* Child, const FMargin& Padding = FMargin(18.f, 14.f),
		const FLinearColor& Fill = PanelFill, const FLinearColor& Outline = Edge);
	/** A solid bar: a horizontal rule (Width 0: stretch) or a vertical stripe. */
	UWidget* MakeBar(UWidgetTree& Tree, const FLinearColor& Color, float Width, float Height);
	/** Section heading: a brass tick, the title in spaced capitals and a rule running to the right. */
	UWidget* MakeSectionHeader(UWidgetTree& Tree, const FString& Title);
	/** Flat framed button with a spaced-capitals label. */
	UButton* MakeButton(UWidgetTree& Tree, const FString& Label, UTextBlock** OutLabel = nullptr);
}
