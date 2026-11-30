// Movement smoothness debugging: a per-frame position log on every world, and a client-driven walk test.

#include "Soldier.h"

#include "SquadGameState.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSquadMoveTrace, Log, All);

namespace
{
	TAutoConsoleVariable<int32> CVarMoveTrace(
		TEXT("squad.MoveTrace"), 0,
		TEXT("1: log every moving soldier's position, speed and step state every frame, on this world (server and clients; debug)."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarMoveTestShuttle(
		TEXT("squad.MoveTestShuttle"), 0,
		TEXT("N > 0 (client): the local player's soldier 1 walks N cells east, waits a second, walks back, and so on, ordered from the client like a click (debug)."),
		ECVF_Default);
}

void ASoldier::TickMoveDebug(float DeltaSeconds)
{
#if !UE_BUILD_SHIPPING
	const FVector Location = GetActorLocation();
	if (CVarMoveTrace.GetValueOnGameThread() != 0 && DeltaSeconds > 0.f)
	{
		const float Speed = FVector::Dist2D(Location, MoveTraceLastLocation) / DeltaSeconds;
		MoveTraceQuietTime = (IsMoving() || Speed > 1.f) ? 0.f : MoveTraceQuietTime + DeltaSeconds;
		if (MoveTraceQuietTime < 0.3f)
		{
			UE_LOG(LogSquadMoveTrace, Log, TEXT("MoveTrace %s %s t=%.4f dt=%.4f x=%.2f y=%.2f v=%.1f step=%d path=%d cell=%d,%d err=%.1f netx=%.2f age=%.3f spd=%.0f"),
				HasAuthority() ? TEXT("S") : TEXT("C"), *GetName(), GetWorld()->GetTimeSeconds(), DeltaSeconds,
				Location.X, Location.Y, Speed, bStepping ? 1 : 0, Path.Num(), CurrentCell.X, CurrentCell.Y, NetSmoothError.Size(), NetState.Location.X, GetWorld()->GetTimeSeconds() - LastNetStateTime, GetCurrentMoveSpeed());
		}
	}
	MoveTraceLastLocation = Location;

	const int32 Shuttle = CVarMoveTestShuttle.GetValueOnGameThread();
	if (Shuttle > 0 && !HasAuthority() && SquadIndex == 0 && IsOwnedByLocalPlayer() && !bDead)
	{
		const ASquadGameState* State = GetWorld()->GetGameState<ASquadGameState>();
		const bool bCanMove = State && (State->GetPhase() == EMatchPhase::Combat || State->GetPhase() == EMatchPhase::Deployment);
		MoveShuttleIdle = (IsMoving() || !bCanMove) ? 0.f : MoveShuttleIdle + DeltaSeconds;
		if (MoveShuttleIdle > 1.f)
		{
			MoveShuttleIdle = -2.f; // Give the order time to reach the server before trying again.
			const FIntPoint Goal(CurrentCell.X + MoveShuttleSign * Shuttle, CurrentCell.Y);
			MoveShuttleSign = -MoveShuttleSign;
			UE_LOG(LogSquadMoveTrace, Log, TEXT("MoveTestShuttle %s: order (%d,%d) -> (%d,%d)"), *GetName(), CurrentCell.X, CurrentCell.Y, Goal.X, Goal.Y);
			MoveToCell(Goal);
		}
	}
#endif
}
