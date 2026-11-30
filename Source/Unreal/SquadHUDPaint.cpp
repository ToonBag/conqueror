#include "SquadHUDPaint.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

FSquadHUDPainter::FSquadHUDPainter(FSlateWindowElementList& InOut, const FGeometry& InGeo, int32 InLayer)
	: Out(InOut), Geo(InGeo), Layer(InLayer)
{
	White.TintColor = FSlateColor(FLinearColor::White);
}

void FSquadHUDPainter::Box(float X, float Y, float W, float H, const FLinearColor& Color, int32 LayerOffset) const
{
	if (W <= 0.f || H <= 0.f || Color.A <= 0.f)
	{
		return;
	}
	FSlateDrawElement::MakeBox(Out, Layer + LayerOffset, Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
		&White, ESlateDrawEffect::None, Color);
}

void FSquadHUDPainter::Glass(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Outline, float Chamfer,
	bool bAccentTop, int32 LayerOffset) const
{
	if (W <= 0.f || H <= 0.f)
	{
		return;
	}
	const float C = FMath::Clamp(FMath::FloorToFloat(Chamfer), 0.f, FMath::Min(W, H) * 0.5f);
	// Fill: the cut corners as 1-unit strips (no custom vertex buffers), the middle as one box.
	for (int32 I = 0; I < static_cast<int32>(C); ++I)
	{
		Box(X, Y + I, W - (C - I), 1.f, Fill, LayerOffset);                        // Top rows, cut on the right.
		Box(X + (C - I), Y + H - 1.f - I, W - (C - I), 1.f, Fill, LayerOffset);   // Bottom rows, cut on the left.
	}
	Box(X, Y + C, W, H - 2.f * C, Fill, LayerOffset);

	// Hairline edge round the cut shape.
	if (Outline.A > 0.f)
	{
		const TArray<FVector2f> Points = {
			FVector2f(X + 0.5f, Y + 0.5f), FVector2f(X + W - C - 0.5f, Y + 0.5f), FVector2f(X + W - 0.5f, Y + C + 0.5f),
			FVector2f(X + W - 0.5f, Y + H - 0.5f), FVector2f(X + C + 0.5f, Y + H - 0.5f), FVector2f(X + 0.5f, Y + H - C - 0.5f),
			FVector2f(X + 0.5f, Y + 0.5f) };
		FSlateDrawElement::MakeLines(Out, Layer + LayerOffset + 1, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Outline, true, 1.f);
	}
	if (bAccentTop)
	{
		Box(X, Y, W - C, 2.f, SquadUI::Accent, LayerOffset + 1);
	}
}

void FSquadHUDPainter::Panel(float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Outline, float Thickness, int32 LayerOffset) const
{
	Glass(X, Y, W, H, Fill, Outline, SquadUI::ChamferFor(H), false, LayerOffset);
}

void FSquadHUDPainter::Chevrons(int32 Count, float CentreX, float Y, float HalfWidth, float Thickness, const FLinearColor& Color, int32 LayerOffset) const
{
	Count = FMath::Clamp(Count, 1, 4);
	const float Drop = HalfWidth * 0.6f, Step = FMath::Max(HalfWidth * 0.62f, Thickness + 2.f);
	const float BottomTip = Y + Drop + (Count - 1) * Step;
	for (int32 I = 0; I < Count; ++I)
	{
		const float TipY = BottomTip - I * Step;
		TArray<FVector2f> Points = { FVector2f(CentreX - HalfWidth, TipY - Drop), FVector2f(CentreX, TipY), FVector2f(CentreX + HalfWidth, TipY - Drop) };
		FSlateDrawElement::MakeLines(Out, Layer + LayerOffset, Geo.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	}
}

void FSquadHUDPainter::Frame(float X, float Y, float W, float H, const FLinearColor& Color, float T, int32 LayerOffset) const
{
	Box(X, Y, W, T, Color, LayerOffset);
	Box(X, Y + H - T, W, T, Color, LayerOffset);
	Box(X, Y + T, T, H - 2.f * T, Color, LayerOffset);
	Box(X + W - T, Y + T, T, H - 2.f * T, Color, LayerOffset);
}

FVector2D FSquadHUDPainter::Measure(const FString& Str, const FSlateFontInfo& Font) const
{
	if (!FSlateApplication::IsInitialized() || Str.IsEmpty())
	{
		return FVector2D::ZeroVector;
	}
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, Font);
}

FVector2D FSquadHUDPainter::Text(const FString& Str, const FSlateFontInfo& Font, float X, float Y, const FLinearColor& Color, int32 LayerOffset) const
{
	const FVector2D Size = Measure(Str, Font);
	if (Color.A > 0.f && !Str.IsEmpty())
	{
		FSlateDrawElement::MakeText(Out, Layer + LayerOffset,
			Geo.ToPaintGeometry(FVector2f(Size.X + 2.f, Size.Y), FSlateLayoutTransform(FVector2f(X, Y))), Str, Font, ESlateDrawEffect::None, Color);
	}
	return Size;
}

FVector2D FSquadHUDPainter::TextRight(const FString& Str, const FSlateFontInfo& Font, float RightX, float Y, const FLinearColor& Color, int32 LayerOffset) const
{
	return Text(Str, Font, RightX - Measure(Str, Font).X, Y, Color, LayerOffset);
}

FVector2D FSquadHUDPainter::TextCentred(const FString& Str, const FSlateFontInfo& Font, float CentreX, float Y, const FLinearColor& Color, int32 LayerOffset) const
{
	return Text(Str, Font, CentreX - Measure(Str, Font).X * 0.5f, Y, Color, LayerOffset);
}
