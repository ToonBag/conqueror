#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SquadHUDWidget.generated.h"

class ASquadHUD;
class ASquadPlayerController;
class ASoldier;
struct FSquadHUDPainter;

/**
 * The always-on HUD layer (GDD §13.4), a full-screen UMG widget painted with Slate in the SquadUI style:
 *  - squad bar (bottom centre): one card per soldier: weapon, health, ammo, kit, stance, stress, status tags;
 *  - score bar and VP hold strip (top centre), and the result banner until the debrief arrives;
 *  - kill feed (top right) and notices (under the score bar).
 * It never takes clicks: it tells ASquadHUD where the squad cards are, and the controller's existing click
 * handling selects soldiers from that. The minimap, tactical map, menus and wheels are still canvas (ASquadHUD).
 */
UCLASS()
class UNREAL_API USquadHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Init(ASquadHUD& InHUD, ASquadPlayerController& InPC);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** Returns the bar's top edge (local units), or the screen bottom if no bar. */
	void PaintSquadBar(const FSquadHUDPainter& P, const FVector2D& Size, const FVector2D& Mouse) const;
	void PaintCard(const FSquadHUDPainter& P, const ASoldier& Soldier, float X, float Y, bool bHover) const;
	/** Returns the bottom of what it drew (for the notices). */
	float PaintMatchStatus(const FSquadHUDPainter& P, const FVector2D& Size) const;
	void PaintKillFeed(const FSquadHUDPainter& P, const FVector2D& Size) const;
	void PaintNotices(const FSquadHUDPainter& P, const FVector2D& Size, float Top) const;

	TWeakObjectPtr<ASquadHUD> HUD;
	TWeakObjectPtr<ASquadPlayerController> PC;
};
