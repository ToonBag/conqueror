#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CoverData.h"
#include "SupplyTypes.h"
#include "GridManager.generated.h"

class ASoldier;
class UStaticMeshComponent;
class UMaterialInterface;

/** What a cover object puts on one grid cell. The cell can't be walked through (unless bPassable). */
struct FGridCoverCell
{
	ECoverType Type = ECoverType::None;
	bool bBlocksLineOfSight = false;
	/** The piece runs along world X (else along Y). Walls are thin slabs across the cell in this direction. */
	bool bRunsAlongX = true;
	/**
	 * Rubble of a breached wall (GDD §9.4): soldiers can walk onto / through the cell, and it still gives its cover
	 * type (low wall) to adjacent soldiers and blocks sight / grenades like that type. Counts as open ground for
	 * wall-end checks (corners, leaning out).
	 */
	bool bPassable = false;
	/**
	 * The cover is a solid block filling the whole cell (vehicles, wells, crate stacks), not a slab across it:
	 * grenades are stopped anywhere in the cell (below the type's height), and maps draw a full square.
	 */
	bool bFillsCell = false;
	TWeakObjectPtr<AActor> Owner;
};

/** Part of a cover cell for collisions: an axis-aligned box on the ground plane (world XY) and that part's cover. */
struct FCoverSlab
{
	FVector2D Min = FVector2D::ZeroVector;
	FVector2D Max = FVector2D::ZeroVector;
	ECoverType Type = ECoverType::None;
	bool bFullHeight = false;

	bool Contains(const FVector& P) const { return P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y; }
};

/** The cover a target has against one attacker. */
struct FCoverResult
{
	ECoverType Type = ECoverType::None;
	/** Cell of the cover object providing it. */
	FIntPoint CoverCell = FIntPoint::ZeroValue;
	/** Percentage points taken off the attacker's hit chance (already reduced if the target isn't leaning). */
	float Reduction = 0.f;
	/** The target faces the cover and leans on it (full value). False: its back is to the cover. */
	bool bLeaning = true;
};

/**
 * A soldier leaning on the end cell of a full wall looks out past the wall's edge (GDD §9.2). It sees, and
 * can be seen from, the far side of the wall as if standing on PeekCell, the open cell beside the wall's end.
 */
struct FWallPeek
{
	/** The wall cell the soldier leans on. */
	FIntPoint WallCell = FIntPoint::ZeroValue;
	/** Open cell beside the wall's end, in the wall's row: where sight lines start. */
	FIntPoint PeekCell = FIntPoint::ZeroValue;
	/** From the soldier towards the wall (one step). */
	FIntPoint Toward = FIntPoint::ZeroValue;
	/** From the wall's end cell out past its edge (one step). */
	FIntPoint Edge = FIntPoint::ZeroValue;
	/**
	 * The wall carries on away from the soldier beyond WallCell (it stands at a building corner or the end of a
	 * wall running the way it faces): it leans out and looks down the wall's outer face instead of over it.
	 */
	bool bAlongWall = false;

	/**
	 * The area the soldier sees by leaning out: everything beyond the wall's row (back over the wall and out
	 * on the open side alike) - or, looking down a wall's face (bAlongWall), from the open column outwards.
	 */
	bool Covers(FIntPoint Cell) const
	{
		const FIntPoint Rel = Cell - WallCell;
		const int32 Out = Rel.X * Edge.X + Rel.Y * Edge.Y;
		return Rel.X * Toward.X + Rel.Y * Toward.Y >= 1 && (!bAlongWall || Out >= 1);
	}
};

/** GDD §9.3: a soldier right behind a window looking out of it, as if from the open cell just outside. */
struct FWindowView
{
	/** The window cell. */
	FIntPoint WindowCell = FIntPoint::ZeroValue;
	/** Where sight lines start: the open cell just outside the window (the window cell if that one has cover). */
	FIntPoint ViewCell = FIntPoint::ZeroValue;
	/** From the soldier towards the window (one step): straight out. */
	FIntPoint Toward = FIntPoint::ZeroValue;
	/** Tangent of UCoverData::WindowViewHalfAngle; negative = no sideways limit (90°). */
	float MaxTan = -1.f;

	/** Outside the window (beyond the wall's row) and within the half-angle of straight out, from the window cell. */
	bool Covers(FIntPoint Cell) const
	{
		const FIntPoint Rel = Cell - WindowCell;
		const int32 Out = Rel.X * Toward.X + Rel.Y * Toward.Y;
		const int32 Side = FMath::Abs(Rel.X * Toward.Y - Rel.Y * Toward.X);
		return Out >= 1 && (MaxTan < 0.f || Side <= Out * MaxTan + KINDA_SMALL_NUMBER);
	}
};

/**
 * Owns the flat ground and the movement grid. One cell = CellSize cm (100 = 1 metre).
 * The actor's location is the centre of the grid; the ground mesh is sized to match the grid.
 */
UCLASS()
class UNREAL_API AGridManager : public AActor
{
	GENERATED_BODY()

public:
	AGridManager();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Edge length of one grid cell, in cm. 100 = 1 metre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid", meta = (ClampMin = "10"))
	float CellSize = 100.f;

	/** Number of cells along X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid", meta = (ClampMin = "1"))
	int32 GridSizeX = 30;

	/** Number of cells along Y. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid", meta = (ClampMin = "1"))
	int32 GridSizeY = 30;

	/** Material for the ground. If it has "GridOrigin" (vector) and "CellSize" (scalar) parameters they are filled in. */
	UPROPERTY(EditAnywhere, Category = "Grid")
	TObjectPtr<UMaterialInterface> GroundMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Grid")
	TObjectPtr<UStaticMeshComponent> Ground;

	/** Cover reductions and arc. Falls back to UCoverData class defaults (GDD §9.1) if unset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grid|Cover")
	TObjectPtr<UCoverData> CoverData;

	/** GDD §3.5: this map's match time limit in seconds, after which the match is decided on points (0: the game mode's default, 20 minutes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match", meta = (ClampMin = "0"))
	float MatchTimeLimit = 0.f;

	/** GDD §10.7: this map's pre-deployment time in seconds (0: the game mode's default, 180 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match", meta = (ClampMin = "0"))
	float DeploymentTime = 0.f;

	/**
	 * GDD §10.7: each team's supply pool, as amounts per squad (the team's total is rounded down). Empty: the
	 * defaults (0.4 MG, 0.6 SMG, 2 ammo packs, 2 grenades, 1 medkit, 0.4 C4 per squad).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	TArray<FSupplyRate> SupplyRates;

	/** Square drawn on the cell under the mouse cursor. */
	UPROPERTY(VisibleAnywhere, Category = "Grid")
	TObjectPtr<UStaticMeshComponent> HoverHighlight;

	/** World position of the centre of a cell, at ground height. */
	UFUNCTION(BlueprintPure, Category = "Grid")
	FVector CellToWorld(FIntPoint Cell) const;

	/** Cell containing a world position. Returns false if outside the grid. */
	UFUNCTION(BlueprintPure, Category = "Grid")
	bool WorldToCell(const FVector& WorldLocation, FIntPoint& OutCell) const;

	UFUNCTION(BlueprintPure, Category = "Grid")
	bool IsInBounds(FIntPoint Cell) const;

	/**
	 * True if a soldier (other than Ignore) that blocks Ignore is standing in or stepping into the cell. Soldiers of
	 * Ignore's own team don't block it (allies walk through and may share a cell, GDD §10.2) unless bAvoidAllies is
	 * set; with no Ignore every soldier counts.
	 */
	bool IsCellOccupied(FIntPoint Cell, const ASoldier* Ignore = nullptr, bool bAvoidAllies = false) const;

	/** True if a cover object (wall, hay bale, tree...) stands on the cell. */
	bool IsCellBlockedByCover(FIntPoint Cell) const
	{
		const FGridCoverCell* Cover = CoverCells.Find(Cell);
		return Cover && !Cover->bPassable; // Rubble (GDD §9.4) gives cover but can be walked over.
	}

	/** In bounds, no cover object and no soldier blocking Ignore (see IsCellOccupied). */
	bool IsCellPassable(FIntPoint Cell, const ASoldier* Ignore = nullptr, bool bAvoidAllies = false) const;

	/**
	 * True if the cell is passable and not the destination of a soldier blocking Ignore. Player orders may stack
	 * allies (default); cells picked automatically (bots, step-backs, fallbacks) pass bAvoidAllies to keep apart.
	 */
	bool IsCellFreeAsDestination(FIntPoint Cell, const ASoldier* Ignore = nullptr, bool bAvoidAllies = false) const;

	/** 4-directional BFS path from Start to Goal (Start excluded, Goal included), routing around soldiers. */
	bool FindPath(FIntPoint Start, FIntPoint Goal, const ASoldier* Mover, TArray<FIntPoint>& OutPath) const;

	/** Nearest free cell to Desired (spiral search), clear of allies too. */
	bool FindNearestFreeCell(FIntPoint Desired, const ASoldier* Ignore, FIntPoint& OutCell) const;

	// ---------------------------------------------------------------- Cover (GDD §9)

	void RegisterCoverCell(FIntPoint Cell, ECoverType Type, bool bBlocksLineOfSight, AActor* CoverOwner, bool bRunsAlongX = true, bool bPassable = false, bool bFillsCell = false);
	void UnregisterCover(const AActor* CoverOwner);

	/**
	 * Call after cover changes during play (a wall breached, GDD §9.4): bumps the cover revision and fires
	 * OnCoverChanged so anything caching cover / paths / sight (HUD previews, bots) can refresh.
	 */
	void NotifyCoverChanged();

	/** Increments whenever cover changes during play. */
	int32 GetCoverRevision() const { return CoverRevision; }

	FSimpleMulticastDelegate OnCoverChanged;

	const FGridCoverCell* GetCoverCell(FIntPoint Cell) const { return CoverCells.Find(Cell); }

	/** Cover type on Cell (None if open), and whether it is flagged full height. For tests and editor scripts. */
	UFUNCTION(BlueprintPure, Category = "Grid|Cover")
	ECoverType GetCoverTypeAt(FIntPoint Cell, bool& bOutFullHeight) const
	{
		const FGridCoverCell* Cover = CoverCells.Find(Cell);
		bOutFullHeight = Cover && Cover->bBlocksLineOfSight;
		return Cover ? Cover->Type : ECoverType::None;
	}

	/** Every cell a cover object stands on (for the minimap). */
	const TMap<FIntPoint, FGridCoverCell>& GetCoverCells() const { return CoverCells; }

	const UCoverData* GetCoverData() const;

	/**
	 * Best cover a soldier on TargetCell has against fire from AttackerCell: a cover object on one of the
	 * four orthogonally adjacent cells counts if the attacker is within CoverArcHalfAngle of that side, and
	 * the attacker isn't touching that same cover from the other side. TargetYaw is the target's facing: cover
	 * it isn't facing (not leaning on) only gives part of its value. Pass no yaw to ignore facing.
	 */
	FCoverResult GetCoverAgainst(FIntPoint TargetCell, FIntPoint AttackerCell, TOptional<float> TargetYaw = {}) const;

	/** True if a soldier facing Yaw leans on the cover on the orthogonal neighbour Side of its cell. */
	bool IsLeaningToward(FIntPoint Side, float Yaw) const;

	/** Wall edges a soldier on Cell facing Yaw is leaning out past (usually none, at most two). */
	void GetWallPeeks(FIntPoint Cell, float Yaw, TArray<FWallPeek>& OutPeeks) const;

	/**
	 * GDD §9.3: windows a soldier on Cell with its eyes at SightHeight (cm) looks out of: each orthogonally adjacent
	 * window cell, if SightHeight is between its sill and top. None if UCoverData::WindowViewHalfAngle is 0.
	 */
	void GetWindowViews(FIntPoint Cell, float SightHeight, TArray<FWindowView, TInlineAllocator<4>>& OutViews) const;

	/**
	 * True if the cover on Cell + Side is a cover piece in its own right (for the HUD overlays): hay bales, low walls,
	 * windows, trees, and a full wall only at a corner or wall end (open ground beside the wall cell along the face the
	 * soldier is against). The middle of a full wall's face blocks sight but isn't shown as cover. False if no cover.
	 */
	bool IsCoverPiece(FIntPoint Cell, FIntPoint Side) const;

	/**
	 * Direction (orthogonal neighbour offset) of the adjacent cover a soldier on Cell facing Yaw should lean on, if any.
	 * Only cover pieces (IsCoverPiece): the middle of a full wall's face is never leaned on (GDD §9.2).
	 */
	bool FindCoverToLeanOn(FIntPoint Cell, float Yaw, FIntPoint& OutSide) const;

	/**
	 * GDD §9.3: true if the sight line from From's centre at FromHeight (cm) to To's centre at ToHeight
	 * passes no cover. Full walls (and trees) always block; hay bales and low walls block where the line
	 * runs below their top; windows only let it through between sill and top. A line running exactly
	 * through a grid corner is only blocked if both cells beside the corner block it.
	 */
	bool HasLineOfSight(FIntPoint From, FIntPoint To, float FromHeight, float ToHeight) const;

	/**
	 * GDD §7.1: true if cover on the line from BlastCell's centre to TargetCell's centre shields a soldier on
	 * TargetCell whose head is at TargetHeight (cm, its sight height) from a grenade going off on BlastCell. Full
	 * walls, wall corners and trees always shield. Hay bales, low walls and windows shield too, unless the cover cell
	 * touches TargetCell (diagonals included) and TargetHeight is above its top / the window sill: the soldier is
	 * peering over or through it, so standing and crouched soldiers there are caught and prone ones are not.
	 * A line exactly through a grid corner is only shielded if both cells beside the corner shield.
	 */
	bool IsBlastShielded(FIntPoint BlastCell, FIntPoint TargetCell, float TargetHeight) const;

	/**
	 * GDD §7: true if a grenade flying from Start to End along a parabola bulging ArcHeight (cm) above the
	 * straight line between them touches no cover (see UCoverData::BlocksGrenade). Heights are measured from
	 * the grid's ground.
	 */
	bool IsGrenadeArcClear(const FVector& Start, const FVector& End, float ArcHeight) const;

	/**
	 * GDD §7, §16: what a wall-like cover cell (walls, windows, low walls, bales) fills, for grenade and bullet
	 * collisions: a slab along the piece (UCoverData::GetGrenadeSlabHalfThickness), plus an arm towards each wall of
	 * the same kind that meets it at a right angle (a corner or T junction keeps both walls). A run's end at a
	 * junction stops at the crossing wall's far face, as the wall meshes do. Returns how many boxes it wrote (0 for
	 * no cover, solid blocks and trees, which callers handle themselves).
	 */
	int32 GetCoverSlabs(FIntPoint Cell, FCoverSlab (&OutSlabs)[3]) const;

	virtual void Tick(float DeltaSeconds) override;

	void RegisterSoldier(ASoldier* Soldier);
	void UnregisterSoldier(ASoldier* Soldier);

	/** Every soldier on the grid (living and dead). Entries may be stale. */
	const TArray<TWeakObjectPtr<ASoldier>>& GetSoldiers() const { return Soldiers; }

	void SetHoveredCell(bool bVisible, FIntPoint Cell = FIntPoint::ZeroValue);

	/** The battlefield cell under the cursor (local player), if any. */
	bool GetHoveredCell(FIntPoint& OutCell) const { OutCell = HoveredCell; return bHoverVisible; }

	/** First grid manager in the world. */
	static AGridManager* Find(const UObject* WorldContextObject);

private:
	/**
	 * Walks the cells the segment between From's and To's centres crosses (not the two end cells) and returns false as
	 * soon as Blocks says one blocks. TIn / TOut (0..1 along the segment) are where the line enters and leaves the cell.
	 * Exactly through a grid corner, it is blocked only if both cells beside the corner block.
	 */
	bool IsGridLineClear(FIntPoint From, FIntPoint To, TFunctionRef<bool(FIntPoint Cell, double TIn, double TOut)> Blocks) const;

public:
	/** True if the sight line between the two cell centres passes through Cell (the end cells never count). */
	bool DoesLineCrossCell(FIntPoint From, FIntPoint To, FIntPoint Cell) const;

private:

	/** World position of the grid's minimum corner. */
	FVector GetGridOrigin() const;

	/** Server: mark every soldier spotted / unspotted by the opposing team (GDD §9.3). */
	void UpdateTeamVision();

	TArray<TWeakObjectPtr<ASoldier>> Soldiers;

	bool bHoverVisible = false;
	FIntPoint HoveredCell = FIntPoint::ZeroValue;

	TMap<FIntPoint, FGridCoverCell> CoverCells;

	int32 CoverRevision = 0;
};
