#pragma once

// GDD §13: a soldier's squad number (1-4) shown as rank chevrons. The overhead chevrons are drawn on the HUD; the
// floor chevrons on a move destination are flat meshes on the ground (ASoldier) and, for moves queued during
// pre-deployment, HUD lines projected onto the ground. Both floor versions use this geometry.

#include "CoreMinimal.h"

namespace SquadRankMarks
{
	/** Floor chevron sizes in cm (a cell is 100 cm; the destination square is 90 cm). */
	constexpr float FloorArmBack = 15.f;   // From an arm's outer end to the tip, along the move.
	constexpr float FloorArmSide = 19.f;   // From the centre line to an arm's outer end, across the move.
	constexpr float FloorSpacing = 14.f;   // Between consecutive tips.
	constexpr float FloorThickness = 7.f;  // Stroke width.

	/**
	 * The floor chevrons' arms as segments in the cell's local frame (cm, origin at the cell centre, +X along the
	 * move, so the chevrons point the way the soldier is going). Count is clamped to 1-4; the group is centred.
	 */
	inline void GetFloorChevronArms(int32 Count, TArray<TPair<FVector2D, FVector2D>>& OutArms)
	{
		OutArms.Reset();
		Count = FMath::Clamp(Count, 1, 4);
		const float Length = FloorArmBack + (Count - 1) * FloorSpacing;
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector2D Tip(-Length * 0.5f + FloorArmBack + I * FloorSpacing, 0.f);
			OutArms.Emplace(Tip + FVector2D(-FloorArmBack, FloorArmSide), Tip);
			OutArms.Emplace(Tip + FVector2D(-FloorArmBack, -FloorArmSide), Tip);
		}
	}
}
