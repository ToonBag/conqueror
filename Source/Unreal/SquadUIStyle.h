#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Layout/Margin.h"
#include "Types/SlateEnums.h"
#include "SquadTypes.h"
#include "SquadUIStyle.generated.h"

class UWidgetTree;
class UWidget;
class UTextBlock;
class UButton;
class UEditableTextBox;
class UFont;

/**
 * The in-game UI style kit (GDD §13.4): "tactical glass". Dark see-through panels with a hairline edge and two
 * cut corners (top right, bottom left), an amber accent line on key panels, condensed Rajdhani for words and
 * IBM Plex Mono for numbers, teal for good states, orange / red for warnings, team colours as accents.
 *
 * Every screen uses it: the UMG screens through the builders below, the HUD layer and graphs through
 * FSquadHUDPainter, and the canvas panels through ASquadHUD (same colours, CanvasFont). Change the look here.
 */
namespace SquadUI
{
	/** sRGB hex as a linear colour (what Slate and the canvas expect). */
	inline FLinearColor Hex(uint8 R, uint8 G, uint8 B, float Alpha = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B));
		C.A = Alpha;
		return C;
	}

	// ---- Palette.
	/** Full-screen backdrops. */
	inline const FLinearColor Ink = Hex(5, 8, 10);
	/** Panel glass. */
	inline const FLinearColor PanelFill = Hex(12, 16, 18, 0.82f);
	/** A raised row, hovered or own item. */
	inline const FLinearColor PanelRaised = Hex(28, 36, 40, 0.88f);
	/** Hairline panel edges. */
	inline const FLinearColor Edge = Hex(220, 235, 240, 0.20f);
	/** Main text. */
	inline const FLinearColor TextHi = Hex(230, 238, 240);
	/** Secondary text. */
	inline const FLinearColor TextLo = Hex(147, 163, 168);
	/** Labels, column heads, fine print. */
	inline const FLinearColor TextFaint = Hex(110, 124, 129);
	/** Accent: amber (selection, headings, the clock, primary buttons, victory). */
	inline const FLinearColor Accent = Hex(240, 178, 60);
	/** Good states (active, cover, ready). */
	inline const FLinearColor Good = Hex(111, 211, 181);
	/** Warnings (stunned, spotted). */
	inline const FLinearColor Warn = Hex(240, 137, 74);
	/** Danger (injured, defeat, team kills). */
	inline const FLinearColor Danger = Hex(255, 107, 90);
	/** Empty bar segments and tracks. */
	inline const FLinearColor Track = Hex(42, 52, 56, 0.9f);

	/** Team colour at full strength (bars, stripes, graph lines). */
	FLinearColor TeamColor(ESquadTeam Team);
	/** Team colour for text on glass. */
	FLinearColor TeamText(ESquadTeam Team);
	inline const TCHAR* TeamName(ESquadTeam Team) { return Team == ESquadTeam::Axis ? TEXT("AXIS") : TEXT("ALLIES"); }

	// ---- Fonts (Rajdhani + IBM Plex Mono from Content/UI/Fonts; engine Roboto if the files are missing).
	enum class EFont : uint8
	{
		/** Huge result titles. */
		Display,
		/** Section and panel headings, weapon names. */
		Heading,
		/** Small spaced capitals: column heads, tags. */
		Label,
		/** Running text and names. */
		Body,
		/** Numbers (monospaced). */
		Numeric
	};
	/** Size is in the old Roboto units: Rajdhani is scaled up to match its smaller x-height. */
	FSlateFontInfo Font(EFont Kind, float Size);
	/** The runtime font assets (rooted; usable by canvas text). Mono: IBM Plex Mono, else Rajdhani. */
	UFont* FontAsset(bool bMono);

	// ---- Panels.
	/** Cut-corner size for a panel of this height. */
	inline float ChamferFor(float Height) { return FMath::Clamp(Height * 0.12f, 4.f, 12.f); }

	/** Flat fill with a thin square outline (plain UMG brushes: tags, button states). */
	FSlateBrush PanelBrush(const FLinearColor& Fill, const FLinearColor& Outline = Edge, float OutlineWidth = 1.f);

	// ---- Builders. Each constructs into Tree and returns the new widget.
	UTextBlock* MakeText(UWidgetTree& Tree, const FString& Str, EFont Kind, float Size, const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Left);
	/**
	 * A glass panel around Child: cut corners, hairline edge, optional amber accent line along the top. With
	 * bBlockClicks the panel swallows clicks so they don't reach the battlefield.
	 */
	UWidget* MakePanel(UWidgetTree& Tree, UWidget* Child, const FMargin& Padding = FMargin(18.f, 14.f),
		const FLinearColor& Fill = PanelFill, const FLinearColor& Outline = Edge, bool bAccentTop = false, bool bBlockClicks = false);
	/** A solid bar: a horizontal rule (Width 0: stretch) or a vertical stripe. */
	UWidget* MakeBar(UWidgetTree& Tree, const FLinearColor& Color, float Width, float Height);
	/** Section heading: an amber tick, the title in spaced capitals and a hairline running to the right. */
	UWidget* MakeSectionHeader(UWidgetTree& Tree, const FString& Title);
	/** Button: outlined amber (secondary) or solid amber with dark text (primary). */
	UButton* MakeButton(UWidgetTree& Tree, const FString& Label, UTextBlock** OutLabel = nullptr, bool bPrimary = false);
	/** A single-line text field on dark glass (amber edge when focused). */
	UEditableTextBox* MakeTextField(UWidgetTree& Tree, const FString& Hint);
	/** A small tinted tag ("CO", "BOT", "YOUR TEAM"). */
	UWidget* MakeTag(UWidgetTree& Tree, const FString& Str, const FLinearColor& Color);
}

/** The glass panel behind MakePanel's content: paints the cut-corner shape (and swallows clicks if asked). */
UCLASS()
class UNREAL_API USquadGlassPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	FLinearColor Fill = SquadUI::PanelFill;
	FLinearColor Outline = SquadUI::Edge;
	bool bAccentTop = false;
	bool bBlockClicks = false;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
};
