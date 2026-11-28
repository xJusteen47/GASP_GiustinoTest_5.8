// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

// HEADER_UNIT_SKIP - Not included directly

#include "NetworkPredictionCVars.h"
#include "NetworkPredictionLog.h"
#include "Services/NetworkPredictionInstanceData.h"
#include "Services/NetworkPredictionService_Ticking.inl"

namespace NetworkPredictionCVars
{
	NETSIM_DEVCVAR_SHIPCONST_INT(ForceReconcile,			0, "np.ForceReconcile",				"Force a single reconcile back to the last server-acknoledged frame. When used with np.ForceReconcileExtraFrames, additional frames can be rolled back. No effect on server. Resets after use.");
	NETSIM_DEVCVAR_SHIPCONST_INT(ForceReconcileExtraFrames, 0, "np.ForceReconcileExtraFrames",	"Roll back this extra number of frames during the next targeted reconcile. Must be positive and reasonable given the buffer sizes.");
	NETSIM_DEVCVAR_SHIPCONST_INT(SkipReconcile,				0, "np.SkipReconcile",				"Skip all reconciles");
	NETSIM_DEVCVAR_SHIPCONST_INT(PrintReconciles,			0, "np.PrintReconciles",			"Print reconciles to log");
	NETSIM_DEVCVAR_SHIPCONST_INT(LateCorrection,			1, "np.LateCorrection",				"GAS-NPP fork: a server state older than the client history that differs from the newest frame is injected there (1) or only dropped (0). np.PrintReconciles logs each one");
}

class IFixedRollbackService
{
public:

	virtual ~IFixedRollbackService() = default;
	virtual int32 QueryRollback(FFixedTickState* TickState) = 0;

	virtual void PreStepRollback(const FNetSimTimeStep& Step, const FServiceTimeStep& ServiceStep, const int32 Offset, const bool bFirstStepInResim) = 0;
	virtual void StepRollback(const FNetSimTimeStep& Step, const FServiceTimeStep& ServiceStep) = 0;
};

template<typename InModelDef>
class TFixedRollbackService : public IFixedRollbackService
{
public:

	using ModelDef = InModelDef;
	using StateTypes = typename ModelDef::StateTypes;
	using SyncAuxType = TSyncAuxPair<StateTypes>;

	static constexpr bool bNeedsTickService = FNetworkPredictionDriver<ModelDef>::HasSimulation();

	TFixedRollbackService(TModelDataStore<ModelDef>* InDataStore)
		: DataStore(InDataStore), InternalTickService(InDataStore) { }

	void RegisterInstance(FNetworkPredictionID ID)
	{
		const int32 ClientRecvIdx = DataStore->ClientRecv.GetIndexChecked(ID);
		NpResizeAndSetBit(InstanceBitArray, ClientRecvIdx);

		if (bNeedsTickService)
		{
			InternalTickService.RegisterInstance(ID);
		}
	}

	void UnregisterInstance(FNetworkPredictionID ID)
	{
		const int32 ClientRecvIdx = DataStore->ClientRecv.GetIndexChecked(ID);
		InstanceBitArray[ClientRecvIdx] = false;
		
		if (bNeedsTickService)
		{
			InternalTickService.UnregisterInstance(ID);
		}
	}

	int32 QueryRollback(FFixedTickState* TickState) final override
	{
		npCheckSlow(TickState);
		NpClearBitArray(RollbackBitArray);

		// DataStore->ClientRecvBitMask size can change without us knowing so make sure out InstanceBitArray size stays in sync
		NpResizeBitArray(InstanceBitArray, DataStore->ClientRecvBitMask.Num());

		const int32 Offset = TickState->Offset;
		int32 RollbackFrame = INDEX_NONE;
		for (TConstDualSetBitIterator<FDefaultBitArrayAllocator,FDefaultBitArrayAllocator> BitIt(InstanceBitArray, DataStore->ClientRecvBitMask); BitIt; ++BitIt)
		{
			const int32 ClientRecvIdx = BitIt.GetIndex();
			TClientRecvData<ModelDef>& ClientRecvData = DataStore->ClientRecv.GetByIndexChecked(ClientRecvIdx);
			TInstanceFrameState<ModelDef>& Frames = DataStore->Frames.GetByIndexChecked(ClientRecvData.FramesIdx);

			UE_NP_TRACE_SIM(ClientRecvData.TraceID);
			
			const int32 LocalFrame = ClientRecvData.ServerFrame - Offset;

			// GAS-NPP fork: the frame ring only holds the last Capacity frames. A state older than that (round trip longer than
			// the history, a long hitch) would be compared with, and rolled back into, a slot that already holds a newer frame,
			// and the re-simulation would wrap over its own inputs. There is nothing valid to correct against: drop it, the
			// next update is newer.
			const int32 HistoryFrames = Frames.Buffer.Capacity() - 1;
			if (LocalFrame < 0 || TickState->PendingFrame - LocalFrame > HistoryFrames)
			{
				// Every update of every instance hits this while the round trip exceeds the history: one line per second
				static double LastWarningSeconds = 0.0;
				static int32 SuppressedWarnings = 0;
				const double NowSeconds = FPlatformTime::Seconds();
				if (NowSeconds - LastWarningSeconds >= 1.0)
				{
					UE_LOGF(LogNetworkPrediction, Warning, "Ignoring server state for local frame %d: older than the %d frames of local history (PendingFrame %d, Offset %d). %d more since the last warning",
						LocalFrame, HistoryFrames, TickState->PendingFrame, Offset, SuppressedWarnings);
					LastWarningSeconds = NowSeconds;
					SuppressedWarnings = 0;
				}
				else
				{
					++SuppressedWarnings;
				}

				// GAS-NPP fork (M7-15): dropping it alone left a misprediction in place for good while the round trip stayed past
				// the history (a one-process PIE at 5-15 fps under loss: a rider's optimistic mount the server formed 26 frames
				// later was never corrected). The state cannot be compared with the frame it describes, so it is compared with
				// the newest simulated frame instead and, when they differ, injected there and re-simulated one frame: the client
				// snaps to the newest authoritative state it has, as late as it is, and converges once the round trip is back
				// inside the history. Equal states (a pawn standing still) cost nothing.
				const int32 LateFrame = NpLateCorrectionFrame(TickState->PendingFrame, LocalFrame, HistoryFrames);
				if (LateFrame != INDEX_NONE && NetworkPredictionCVars::LateCorrection() != 0 && !NetworkPredictionCVars::SkipReconcile())
				{
					typename TInstanceFrameState<ModelDef>::FFrame& LateFrameData = Frames.Buffer[LateFrame];
					TInstanceData<ModelDef>& LateInstanceData = DataStore->Instances.GetByIndexChecked(ClientRecvData.InstanceIdx);
					if (FNetworkPredictionDriver<ModelDef>::ShouldReconcile(LateInstanceData.Info.Driver, SyncAuxType(LateFrameData.SyncState, LateFrameData.AuxState),
						SyncAuxType(ClientRecvData.SyncState, ClientRecvData.AuxState)))
					{
						UE_NP_TRACE_SHOULD_RECONCILE(ClientRecvData.TraceID);
						if (NetworkPredictionCVars::PrintReconciles())
						{
							UE_LOGF(LogNetworkPrediction, Warning, "Late correction: server frame %d (local %d) injected at local frame %d", ClientRecvData.ServerFrame, LocalFrame, LateFrame);
						}
						ClientRecvData.LateCorrectionFrame = LateFrame;
						RollbackFrame = (RollbackFrame == INDEX_NONE) ? LateFrame : FMath::Min(RollbackFrame, LateFrame);
						NpResizeAndSetBit(RollbackBitArray, ClientRecvIdx);
					}
				}
				DataStore->ClientRecvBitMask[ClientRecvIdx] = false;
				continue;
			}
			ClientRecvData.LateCorrectionFrame = INDEX_NONE;

			// GAS-NPP fork: the other side of the bound above. Until the server has consumed this client's first input the
			// offset is still 0, so the server frame maps past the local pending frame: that slot was never simulated and
			// comparing it reported false mismatches ("RollbackFrame N AHEAD of PendingFrame 0", a no-op rollback). Nothing
			// to correct yet; a simulated proxy still takes the received input at the head, as below.
			if (LocalFrame > TickState->PendingFrame)
			{
				if (ClientRecvData.NetRole == ROLE_SimulatedProxy)
				{
					Frames.Buffer[TickState->PendingFrame].InputCmd = ClientRecvData.InputCmd;
				}
				DataStore->ClientRecvBitMask[ClientRecvIdx] = false;
				continue;
			}

			typename TInstanceFrameState<ModelDef>::FFrame& LocalFrameData = Frames.Buffer[LocalFrame];

			TInstanceData<ModelDef>& InstanceData = DataStore->Instances.GetByIndexChecked(ClientRecvData.InstanceIdx);

			bool bDoRollback = false;

			if (NetworkPredictionCVars::ForceReconcile() > 0)
			{
				UE_NP_TRACE_SHOULD_RECONCILE(ClientRecvData.TraceID);
				bDoRollback = true;
				// Same bound for the extra frames of a forced rollback
				RollbackFrame = FMath::Max(LocalFrame - FMath::Max(0, NetworkPredictionCVars::ForceReconcileExtraFrames()), TickState->PendingFrame - HistoryFrames);

				if (NetworkPredictionCVars::PrintReconciles())
				{				
					UE_LOGF(LogNetworkPrediction, Warning, "Reconcile activated due to ForceReconcile (to RollbackFrame=%i, including %i extra rollback frames)", RollbackFrame, -(RollbackFrame-LocalFrame));
				}

				NetworkPredictionCVars::SetForceReconcile(0); // reset
			}
			else if (FNetworkPredictionDriver<ModelDef>::ShouldReconcile(InstanceData.Info.Driver, SyncAuxType(LocalFrameData.SyncState, LocalFrameData.AuxState), SyncAuxType(ClientRecvData.SyncState, ClientRecvData.AuxState)))
			{
				UE_NP_TRACE_SHOULD_RECONCILE(ClientRecvData.TraceID);
				bDoRollback = true;
				
				if (NetworkPredictionCVars::PrintReconciles())
				{
					UE_LOGF(LogNetworkPrediction, Warning, "Reconcile required due to Sync/Aux mismatch. LocalFrame: %d. Recv Frame: %d. Offset: %d. Idx: %d", LocalFrame, ClientRecvData.ServerFrame, Offset, LocalFrame % Frames.Buffer.Capacity());

					UE_LOGF(LogNetworkPrediction, Warning, "Received:");
					FNetworkPredictionDriver<ModelDef>::LogUserStates({ClientRecvData.InputCmd, ClientRecvData.SyncState, ClientRecvData.AuxState });

					UE_LOGF(LogNetworkPrediction, Warning, "Local:");
					FNetworkPredictionDriver<ModelDef>::LogUserStates({LocalFrameData.InputCmd, LocalFrameData.SyncState, LocalFrameData.AuxState });
				}
			}

			if (bDoRollback && !NetworkPredictionCVars::SkipReconcile())
			{
				RollbackFrame = (RollbackFrame == INDEX_NONE) ? LocalFrame : FMath::Min(RollbackFrame, LocalFrame);
			}
			else
			{
				// Copy received InputCmd to head. This feels a bit out of place here but is ok for now.
				//	-If we rollback, this isn't needed since rollback will copy the cmd (someone else could cause the rollback though, making this redundant)
				//	-Making a second "no rollback happening" pass on all SPs is an option but the branch here seems better, this is the only place we are touching the head frame buffer though...
				if (ClientRecvData.NetRole == ROLE_SimulatedProxy)
				{
					typename TInstanceFrameState<ModelDef>::FFrame& PendingFrameData = Frames.Buffer[TickState->PendingFrame];
					PendingFrameData.InputCmd = ClientRecvData.InputCmd;
				}
			}
			// Regardless if this instance needs to rollback or not, we are marking it in the RollbackBitArray.
			// This could be a ModelDef setting ("Rollback everyone" or "Just who needs it") 
			// Or maybe something more dynamic/spatial ("rollback all instances within this radius", though to do this you may need to consider some ModelDef independent way of doing so)
			NpResizeAndSetBit(RollbackBitArray, ClientRecvIdx);

			// We've taken care of this instance, reset it for next time
			DataStore->ClientRecvBitMask[ClientRecvIdx] = false;
		}
		
		return RollbackFrame;
	}

	void PreStepRollback(const FNetSimTimeStep& Step, const FServiceTimeStep& ServiceStep, const int32 Offset, const bool bFirstStepInResim)
	{
		if (bFirstStepInResim)
		{
			// Apply corrections for the instances that have corrections on this frame
			ApplyCorrection<false>(ServiceStep.LocalInputFrame, Offset);

			// Everyone must rollback Cue dispatcher and flush
			InternalTickService.BeginRollback(ServiceStep.LocalInputFrame, Step.TotalSimulationTime, Step.Frame);
			
			// Everyone we are managing needs to rollback to this frame, even if they don't have a correction 
			// (this frame or this rollback - they will need to restore their collision data since we are about to retick everyone in step)

			QUICK_SCOPE_CYCLE_COUNTER(NP_Rollback_RestoreFrame);
			TRACE_CPUPROFILER_EVENT_SCOPE(NetworkPrediction::RestoreFrame);

			for (TConstSetBitIterator<> BitIt(InstanceBitArray); BitIt; ++BitIt)
			{
				TClientRecvData<ModelDef>& ClientRecvData = DataStore->ClientRecv.GetByIndexChecked(BitIt.GetIndex());
				TInstanceData<ModelDef>& InstanceData = DataStore->Instances.GetByIndexChecked(ClientRecvData.InstanceIdx);
				TInstanceFrameState<ModelDef>& Frames = DataStore->Frames.GetByIndexChecked(ClientRecvData.FramesIdx);
				typename TInstanceFrameState<ModelDef>::FFrame& LocalFrameData = Frames.Buffer[ServiceStep.LocalInputFrame];

				// Point the view at the restored frame, as if that frame had just been ticked normally. The view is otherwise only
				// updated by DoTick, so until an instance's own resim tick it still describes the newest frame from before the
				// rollback: code that calls into it from another simulation that ticks earlier (or from RestoreFrame itself), e.g.
				// queueing a Mover layered move or applying a gameplay effect, would stamp it with the wrong frame and time.
				RestoreViewToFrame(InstanceData, LocalFrameData, Frames.Buffer[ServiceStep.LocalInputFrame - 1], Step);

				FNetworkPredictionDriver<ModelDef>::RestoreFrame(InstanceData.Info.Driver, LocalFrameData.SyncState.Get(), LocalFrameData.AuxState.Get());
			}
		}
		else
		{
			ApplyCorrection<true>(ServiceStep.LocalInputFrame, Offset);
		}
	}

	void StepRollback(const FNetSimTimeStep& Step, const FServiceTimeStep& ServiceStep) final override
	{
		if (bNeedsTickService)
		{
			InternalTickService.TickResim(Step, ServiceStep);
		}
	}	

private:

	using FrameDataType = typename TInstanceFrameState<ModelDef>::FFrame;

	// Same values DoTick leaves in the view after ticking RestoredFrame: Step is the first resim step, which takes
	// RestoredFrame as input, so the frame and start time that produced it are one step earlier
	static void RestoreViewToFrame(TInstanceData<ModelDef>& InstanceData, FrameDataType& RestoredFrame, const FrameDataType& PreviousFrame, const FNetSimTimeStep& Step)
	{
		FNetworkPredictionStateView* View = InstanceData.Info.View;
		if (!View)
		{
			return;
		}

		// GAS-NPP fork (exact fixed tick rate): the fixed tick step is not constant in whole ms (16, 17, 17 at 60 Hz), so the start
		// time of the tick that produced Frame - 1 comes from the clock, not from this step's StepMS
		const int32 RestoredStartMS = Step.RateMilliHz > 0 ? FNetworkPredictionSimClock::FrameToMS(Step.Frame - 2, Step.RateMilliHz) : Step.TotalSimulationTime - Step.StepMS;
		View->UpdateView(Step.Frame - 1, RestoredStartMS, &RestoredFrame.InputCmd, &RestoredFrame.SyncState, &RestoredFrame.AuxState);
		View->UpdateInterpolationTime(&RestoredFrame.InterpolationTimeMS);
		View->LatestInterpTimeMS = PreviousFrame.InterpolationTimeMS;
	}

	template<bool FlushCorrection>
	void ApplyCorrection(const int32 LocalInputFrame, const int32 Offset)
	{
		// Insert correction data on the right frame
		for (TConstSetBitIterator<> BitIt(RollbackBitArray); BitIt; ++BitIt)
		{
			const int32 ClientRecvIdx = BitIt.GetIndex();
			TClientRecvData<ModelDef>& ClientRecvData = DataStore->ClientRecv.GetByIndexChecked(ClientRecvIdx);

			const int32 LocalFrame = ClientRecvData.LateCorrectionFrame != INDEX_NONE ? ClientRecvData.LateCorrectionFrame : ClientRecvData.ServerFrame - Offset;
			if (LocalFrame == LocalInputFrame)
			{
				ClientRecvData.LateCorrectionFrame = INDEX_NONE;
				// Time to inject
				TInstanceFrameState<ModelDef>& Frames = DataStore->Frames.GetByIndexChecked(ClientRecvData.FramesIdx);
				typename TInstanceFrameState<ModelDef>::FFrame& LocalFrameData = Frames.Buffer[LocalFrame];
				LocalFrameData.SyncState = ClientRecvData.SyncState;
				LocalFrameData.AuxState = ClientRecvData.AuxState;

				TInstanceData<ModelDef>& InstanceData = DataStore->Instances.GetByIndexChecked(ClientRecvData.InstanceIdx);

				// Copy input cmd if SP
				if (ClientRecvData.NetRole == ROLE_SimulatedProxy)
				{
					LocalFrameData.InputCmd = ClientRecvData.InputCmd;
				}

				RollbackBitArray[ClientRecvIdx] = false;
				UE_NP_TRACE_ROLLBACK_INJECT(ClientRecvData.TraceID);

				if (FlushCorrection)
				{
					// Push to component/collision scene immediately (we aren't garunteed to tick next, so get our collision right)
					FNetworkPredictionDriver<ModelDef>::RestoreFrame(InstanceData.Info.Driver, LocalFrameData.SyncState.Get(), LocalFrameData.AuxState.Get());
				}
			}
		}
	}
	
	TBitArray<> InstanceBitArray; // Indices into DataStore->ClientRecv that we are managing
	TBitArray<> RollbackBitArray; // Indices into DataStore->ClientRecv that we should rollback

	TModelDataStore<ModelDef>* DataStore;

	TLocalTickService<ModelDef>	InternalTickService;
};

// ------------------------------------------------------------------------------------------------

class IIndependentRollbackService
{
public:

	virtual ~IIndependentRollbackService() = default;
	virtual void Reconcile(const FVariableTickState* TickState) = 0;
};

template<typename InModelDef>
class TIndependentRollbackService : public IIndependentRollbackService
{
public:

	using ModelDef = InModelDef;
	using StateTypes = typename ModelDef::StateTypes;
	using SyncAuxType = TSyncAuxPair<StateTypes>;

	TIndependentRollbackService(TModelDataStore<ModelDef>* InDataStore)
		: DataStore(InDataStore) { }

	void RegisterInstance(FNetworkPredictionID ID)
	{
		const int32 ClientRecvIdx = DataStore->ClientRecv.GetIndexChecked(ID);
		NpResizeAndSetBit(InstanceBitArray, ClientRecvIdx);

		// Only APs should register for this service. We do not support rollback for independent tick SP actors.
		npEnsureSlow(DataStore->Instances.GetByIndexChecked( DataStore->ClientRecv.GetByIndexChecked(ClientRecvIdx).InstanceIdx ).NetRole == ROLE_AutonomousProxy);
	}

	void UnregisterInstance(FNetworkPredictionID ID)
	{
		const int32 ClientRecvIdx = DataStore->ClientRecv.GetIndexChecked(ID);
		InstanceBitArray[ClientRecvIdx] = false;
	}

	void Reconcile(const FVariableTickState* TickState) final override
	{
		// DataStore->ClientRecvBitMask size can change without us knowing so make sure out InstanceBitArray size stays in sync
		NpResizeBitArray(InstanceBitArray, DataStore->ClientRecvBitMask.Num());

		for (TConstDualSetBitIterator<FDefaultBitArrayAllocator,FDefaultBitArrayAllocator> BitIt(InstanceBitArray, DataStore->ClientRecvBitMask); BitIt; ++BitIt)
		{
			const int32 ClientRecvIdx = BitIt.GetIndex();
			TClientRecvData<ModelDef>& ClientRecvData = DataStore->ClientRecv.GetByIndexChecked(ClientRecvIdx);
			TInstanceFrameState<ModelDef>& Frames = DataStore->Frames.GetByIndexChecked(ClientRecvData.FramesIdx);

			const int32 LocalFrame = ClientRecvData.ServerFrame;
			typename TInstanceFrameState<ModelDef>::FFrame& LocalFrameData = Frames.Buffer[LocalFrame];

			TInstanceData<ModelDef>& Instance = DataStore->Instances.GetByIndexChecked(ClientRecvData.InstanceIdx);

			if (FNetworkPredictionDriver<ModelDef>::ShouldReconcile( Instance.Info.Driver, SyncAuxType(LocalFrameData.SyncState, LocalFrameData.AuxState), SyncAuxType(ClientRecvData.SyncState, ClientRecvData.AuxState) ))
			{
				UE_NP_TRACE_SHOULD_RECONCILE(ClientRecvData.TraceID);
				if (NetworkPredictionCVars::PrintReconciles())
				{
					UE_LOGF(LogNetworkPrediction, Warning, "ShouldReconcile. Frame: %d.", LocalFrame);

					UE_LOGF(LogNetworkPrediction, Warning, "Received:");
					FNetworkPredictionDriver<ModelDef>::LogUserStates({ClientRecvData.InputCmd, ClientRecvData.SyncState, ClientRecvData.AuxState });

					UE_LOGF(LogNetworkPrediction, Warning, "Local:");
					FNetworkPredictionDriver<ModelDef>::LogUserStates({LocalFrameData.InputCmd, LocalFrameData.SyncState, LocalFrameData.AuxState });
				}

				LocalFrameData.SyncState = ClientRecvData.SyncState;
				LocalFrameData.AuxState = ClientRecvData.AuxState;

				FNetworkPredictionDriver<ModelDef>::RestoreFrame(Instance.Info.Driver, LocalFrameData.SyncState.Get(), LocalFrameData.AuxState.Get());

				// Do rollback
				const int32 EndFrame = TickState->PendingFrame;
				for (int32 Frame = LocalFrame; Frame < EndFrame; ++Frame)
				{
					const int32 InputFrame = Frame;
					const int32 OutputFrame = Frame+1;

					typename TInstanceFrameState<ModelDef>::FFrame& InputFrameData = Frames.Buffer[InputFrame];
					typename TInstanceFrameState<ModelDef>::FFrame& OutputFrameData = Frames.Buffer[OutputFrame];

					const FVariableTickState::FFrame& TickData = TickState->Frames[InputFrame];

					FNetSimTimeStep Step {TickData.DeltaMS, TickData.TotalMS, OutputFrame };

					const int32 EndTimeMS = TickData.TotalMS + TickData.DeltaMS;

					TTickUtil<ModelDef>::DoTick(Instance, InputFrameData, OutputFrameData, Step, EndTimeMS, ESimulationTickContext::Resimulate);

					UE_NP_TRACE_PUSH_TICK(Step.TotalSimulationTime, Step.StepMS, Step.Frame);
					UE_NP_TRACE_SIM_TICK(ClientRecvData.TraceID);
				}
			}

			// We've taken care of this instance, reset it for next time
			DataStore->ClientRecvBitMask[ClientRecvIdx] = false;
		}
	}

private:

	TBitArray<> InstanceBitArray; // Indices into DataStore->ClientRecv that we are managing
	TModelDataStore<ModelDef>* DataStore;
};
