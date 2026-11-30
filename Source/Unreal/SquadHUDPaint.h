#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "SquadUIStyle.h"

/**
 * Paints HUD pieces with Slate draw elements in the SquadUI style (GDD §13.4). Coordinates are the widget's local
 * Slate units (1080p reference: the UMG DPI curve scales them to the screen). Used by USquadHUDWidget.
 */
struct FSquadHUDPainter
{
	FSquadHUDPainter(FSlateWindowElementList& InOut, const FGeometry& InGeo, int32 InLayer);

	FSlateWindowElementList& Out;
	const FGeometry& Geo;
	/** Layer for boxes; text and frames go on the layers just above it. */
	int32 Layer;

	/** Solid box. */
	void Box(float X, float Y, float W, float H, const FLinearColor& Color, int32 LayerOffset = 0) const;
	/** Glass panel (GDD §13.4): cut top-right and bottom-left corners, hairline edge, optional amber line along the top. */
	void Glass(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Outline, float Chamfer, bool bAccentTop = false, int32 LayerOffset = 0) const;
	/** Glass panel with the cut-corner size for its height. */
	void Panel(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Outline, float Thickness = 1.f, int32 LayerOffset = 0) const;
	/** Count stacked chevrons pointing down (the squad rank marks, GDD §13), centred on CentreX, top at Y. */
	void Chevrons(int32 Count, float CentreX, float Y, float HalfWidth, float Thickness, const FLinearColor& Color, int32 LayerOffset = 2) const;
	/** Outline only. */
	void Frame(float X, float Y, float W, float H, const FLinearColor& Color, float Thickness, int32 LayerOffset = 1) const;
	FVector2D Measure(const FString& Str, const FSlateFontInfo& Font) const;
	/** Text with its top-left at X, Y; returns its size. */
	FVector2D Text(const FString& Str, const FSlateFontInfo& Font, float X, float Y, const FLinearColor& Color, int32 LayerOffset = 2) const;
	FVector2D TextRight(const FString& Str, const FSlateFontInfo& Font, float RightX, float Y, const FLinearColor& Color, int32 LayerOffset = 2) const;
	FVector2D TextCentred(const FString& Str, const FSlateFontInfo& Font, float CentreX, float Y, const FLinearColor& Color, int32 LayerOffset = 2) const;

	static FLinearColor Alpha(FLinearColor C, float A) { C.A *= A; return C; }

private:
	FSlateBrush White;
};
