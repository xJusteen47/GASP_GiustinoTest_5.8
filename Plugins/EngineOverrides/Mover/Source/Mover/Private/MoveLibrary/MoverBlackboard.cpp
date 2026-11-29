// Copyright Epic Games, Inc. All Rights Reserved.


#include "MoveLibrary/MoverBlackboard.h"

#include "HAL/IConsoleManager.h"
#include "HAL/PlatformStackWalk.h"
#include "MoverLog.h"
#include "MoverSimulationTypes.h"
#include "NetworkPredictionWorldManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MoverBlackboard)



namespace UE::Mover
{
	static int32 GTraceFloorCache = 0;
	static FAutoConsoleVariableRef CVarTraceFloorCache(TEXT("mover.Debug.TraceFloorCache"), GTraceFloorCache,
		TEXT("GSTN fork, temporary F8 replay diagnosis: 1 logs every set and invalidation of the floor cache (LastFloorResult) with the NP frame and, for invalidations, the callstack"));

	void TraceFloorCache(const UObject* Blackboard, const TCHAR* What, bool bWithStack)
	{
		if (GTraceFloorCache == 0 || !Blackboard)
		{
			return;
		}
		const int32 NextFrame = UNetworkPredictionWorldManager::ActiveInstance ? UNetworkPredictionWorldManager::ActiveInstance->GetFixedTickState().GetNextTimeStep().Frame : -1;
		UE_LOG(LogMover, Display, TEXT("TraceFloorCache %s next NP frame %d engine frame %llu on %s"), What, NextFrame, (uint64)GFrameCounter, *Blackboard->GetPathName());
		if (bWithStack)
		{
			ANSICHAR Stack[8192];
			Stack[0] = 0;
			FPlatformStackWalk::StackWalkAndDump(Stack, UE_ARRAY_COUNT(Stack), 1);
			UE_LOG(LogMover, Display, TEXT("TraceFloorCache stack:\n%hs"), Stack);
		}
	}
}

void UMoverBlackboard::Invalidate(FName ObjName)
{
	if (ObjName == CommonBlackboard::LastFloorResult)
	{
		UE::Mover::TraceFloorCache(this, TEXT("invalidate"), true);
	}
	UE::TWriteScopeLock Lock(ObjectsMapLock);
	ObjectsByName.Remove(ObjName);
}

void UMoverBlackboard::Invalidate(EInvalidationReason Reason)
{
	UE::Mover::TraceFloorCache(this, TEXT("invalidate all"), true);
	switch (Reason)
	{
		default:
		case EInvalidationReason::FullReset:
		{
			UE::TWriteScopeLock Lock(ObjectsMapLock);
			ObjectsByName.Empty();
		}
		break;

		// TODO: Support other reasons
	}
}

void UMoverBlackboard::BeginDestroy()
{
	InvalidateAll();
	Super::BeginDestroy();
}
