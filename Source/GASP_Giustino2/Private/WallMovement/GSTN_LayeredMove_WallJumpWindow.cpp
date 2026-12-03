// Wall movement: the wall jump's coyote window (owner 2026-12-01, FGSTN_WallJumpTuning::CoyoteFrames).

#include "WallMovement/GSTN_LayeredMove_WallJumpWindow.h"

#include "Engine/NetSerialization.h"
#include "GSTN_CombatNPTags.h"
#include "Movement/GSTN_MoverButtonInputs.h"
#include "MoverComponent.h"
#include "MoverDataModelTypes.h"
#include "MoverTypes.h"
#include "WallMovement/GSTN_WallMovementDebug.h"
#include "WallMovement/Modes/GSTN_WallMovementModeBase.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_LayeredMove_WallJumpWindow)

namespace GSTNWallTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mover_Wall_JumpWindow, "Mover.Wall.JumpWindow", "The wall jump's coyote window is open: a jump press is a wall jump, not an air jump");
}

namespace GSTNWallJumpWindow
{
	/** A hitstop freeze holds the pawn (a move with Combat.Mover.Frozen, active or queued this frame) */
	bool IsFrozen(const FMoverTickStartData& StartState)
	{
		const FGameplayTag Frozen = GSTNCombatNPTags::Mover_Frozen.GetTag();
		const FLayeredMoveGroup& Moves = StartState.SyncState.LayeredMoves;
		for (const TArray<TSharedPtr<FLayeredMoveBase>>* List : { &Moves.GetActiveMoves(), &Moves.GetQueuedMoves() })
		{
			for (const TSharedPtr<FLayeredMoveBase>& Move : *List)
			{
				if (Move.IsValid() && Move->HasGameplayTag(Frozen, true))
				{
					return true;
				}
			}
		}
		return false;
	}

	/** The same two carriers of the press as the wall mode (UGSTN_ControlledWallMovementMode::TryWallJump), both in the predicted command */
	bool IsJumpPressed(const FMoverTickStartData& StartState)
	{
		bool bPressed = false;
		if (const FGSTN_MoverButtonInputs* Buttons = StartState.InputCmd.InputCollection.FindDataByType<FGSTN_MoverButtonInputs>())
		{
			bPressed = Buttons->Has(FGSTN_MoverButtonInputs::JumpPressed);
		}
		if (const FCharacterDefaultInputs* Inputs = StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>())
		{
			bPressed |= Inputs->bIsJumpJustPressed;
		}
		return bPressed;
	}
}

FGSTN_LayeredMove_WallJumpWindow::FGSTN_LayeredMove_WallJumpWindow()
{
	MixMode = EMoveMixMode::OverrideVelocity;
	Priority = 1;
}

void FGSTN_LayeredMove_WallJumpWindow::Finish(const FMoverTimeStep& TimeStep)
{
	bDone = true;
	// Removed at the next flush: start + duration lands on the start time of the next step
	if (StartSimTimeMs >= 0.0)
	{
		DurationMs = FMath::Max(static_cast<float>(TimeStep.BaseSimTimeMs + TimeStep.StepMs - StartSimTimeMs), 1.f);
	}
}

bool FGSTN_LayeredMove_WallJumpWindow::HasGameplayTag(FGameplayTag TagToFind, bool bExactMatch) const
{
	if (bDone)
	{
		return false;
	}
	const FGameplayTag Window = GSTNWallTags::Mover_Wall_JumpWindow.GetTag();
	return bExactMatch ? TagToFind == Window : Window.MatchesTag(TagToFind);
}

bool FGSTN_LayeredMove_WallJumpWindow::GenerateMove(const FMoverTickStartData& StartState, const FMoverTimeStep& TimeStep, const UMoverComponent* MoverComp, UMoverBlackboard* SimBlackboard, FProposedMove& OutProposedMove)
{
	OutProposedMove.MixMode = EMoveMixMode::OverrideVelocity;
	if (bDone || !MoverComp || WallNormal.IsNearlyZero())
	{
		return false;
	}
	// Back on the ground or on a wall (that wall mode has its own jump) the window is over. Read from the start state's mode, like every input
	const bool bOnWall = Cast<UGSTN_WallMovementModeBase>(MoverComp->FindMovementModeByName(StartState.SyncState.MovementMode)) != nullptr;
	if (bOnWall || !MoverComp->HasGameplayTagInState(StartState.SyncState, Mover_IsInAir, true))
	{
		Finish(TimeStep);
		return false;
	}
	if (GSTNWallJumpWindow::IsFrozen(StartState) || !(bJumpPending || GSTNWallJumpWindow::IsJumpPressed(StartState)))
	{
		return false;
	}

	const FMoverDefaultSyncState* Sync = StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
	const FVector Velocity = Sync ? Sync->GetVelocity_WorldSpace() : FVector::ZeroVector;
	const FVector Up = MoverComp->GetUpDirection();
	// The same launch as on the wall (UGSTN_WallMovementUtils::ComputeWallJumpVelocity): away, up, part of the speed along the wall
	const FVector Away = FVector::VectorPlaneProject(WallNormal, Up).GetSafeNormal(UE_SMALL_NUMBER, WallNormal);
	const FVector Along = FVector::CrossProduct(Up, Away).GetSafeNormal();
	OutProposedMove.LinearVelocity = Away * AwaySpeed + Up * UpSpeed + Along * FVector::DotProduct(Velocity, Along) * HorizontalMomentumScale;
	OutProposedMove.AngularVelocityDegrees = FVector::ZeroVector;
	GSTN_WALL_LOG(1, TEXT("WALL JUMP (coyote%s) vel=%s"), bJumpPending ? TEXT(", squat cut short") : TEXT(""), *GSTNWallDebug::Vec(OutProposedMove.LinearVelocity));
	Finish(TimeStep);
	return true;
}

FLayeredMoveBase* FGSTN_LayeredMove_WallJumpWindow::Clone() const
{
	return new FGSTN_LayeredMove_WallJumpWindow(*this);
}

void FGSTN_LayeredMove_WallJumpWindow::NetSerialize(FArchive& Ar)
{
	Super::NetSerialize(Ar);
	SerializeFixedVector<1, 16>(WallNormal, Ar);
	Ar << AwaySpeed;
	Ar << UpSpeed;
	Ar << HorizontalMomentumScale;
	uint8 Bits = (bJumpPending ? 1 : 0) | (bDone ? 2 : 0);
	Ar.SerializeBits(&Bits, 2);
	bJumpPending = (Bits & 1) != 0;
	bDone = (Bits & 2) != 0;
}

UScriptStruct* FGSTN_LayeredMove_WallJumpWindow::GetScriptStruct() const
{
	return FGSTN_LayeredMove_WallJumpWindow::StaticStruct();
}

FString FGSTN_LayeredMove_WallJumpWindow::ToSimpleString() const
{
	return FString::Printf(TEXT("WallJumpWindow (%.0f ms%s%s)"), DurationMs, bJumpPending ? TEXT(", jump pending") : TEXT(""), bDone ? TEXT(", done") : TEXT(""));
}
