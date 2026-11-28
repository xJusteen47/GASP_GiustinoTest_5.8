// Automation tests of the lag compensation of the attacker side (combat-m4-hits 9, M4 H10): the per-attacker overlay, the history ring
// that rewinds the reaction state with the transform, who rewinds (the handshake's flag) and how far (the view context of the command,
// capped by the PvP cap). No world: the subsystem is a plain object and the entities are stand-ins that implement the snapshot source
// interface.

#include "Misc/AutomationTest.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"
#include "Presentation/GSTN_HitPresentation.h"
#include "Rules/GSTN_CombatRules.h"
#include "Simulation/GSTN_LagCompensation.h"
#include "World/GSTN_CombatWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#define GSTN_NP_TEST_FLAGS (EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace
{
	constexpr float LagStepMs = 16.f;

	/** A victim whose position, damage percent and flags a test sets before each frame */
	struct FLagFakeSource : IGSTN_SnapshotSource
	{
		FVector Location = FVector::ZeroVector;
		double Percent = 0.0;
		uint8 Flags = 0;

		virtual bool ReadSnapshotEntry(int32 Frame, FGSTN_SnapshotEntry& Out) override
		{
			Out.Transform = FTransform(Location);
			Out.Velocity = FVector(Location.X, 0.0, 0.0);
			Out.Reaction = FGSTN_VictimReactionState::Make(Percent, 1.0, Flags, FGSTN_StaggerThreshold());
			Out.bInHitstop = (Flags & GSTNVictimReactionFlags::InHitstop) != 0;
			return true;
		}
	};

	constexpr int32 AttackerId = 1;
	constexpr int32 VictimId = 2;

	/** Frames FirstFrame..LastFrame: the victim at x = frame * 10, percent = frame * 10, in hitstop from HitstopFrom on. Time = frame * 16 ms */
	void PlayFrames(UGSTN_CombatWorldSubsystem& Subsystem, FLagFakeSource& Victim, int32 FirstFrame, int32 LastFrame, int32 HitstopFrom = INT32_MAX)
	{
		for (int32 Frame = FirstFrame; Frame <= LastFrame; ++Frame)
		{
			Victim.Location = FVector(Frame * 10.0, 0.0, 0.0);
			Victim.Percent = Frame * 10.0;
			Victim.Flags = Frame >= HitstopFrom ? GSTNVictimReactionFlags::InHitstop : 0;
			Subsystem.EnsureSnapshot(Frame, Frame * LagStepMs, LagStepMs);
		}
	}

	bool NoPose(int32 EntityId, FTransform& OutPose)
	{
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompOverlayNotSharedTest, "GSTNCombat.NP.Hits.LagComp.OverlayNotSharedSnapshot", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompOverlayNotSharedTest::RunTest(const FString& Parameters)
{
	UGSTN_CombatWorldSubsystem* Subsystem = NewObject<UGSTN_CombatWorldSubsystem>(GetTransientPackage());
	FLagFakeSource Attacker, Victim;
	Subsystem->RegisterEntity(AttackerId, Attacker, nullptr, FGenericTeamId(1), nullptr);
	Subsystem->RegisterEntity(VictimId, Victim, nullptr, FGenericTeamId(2), nullptr);
	Subsystem->RequestHistory(250);
	PlayFrames(*Subsystem, Victim, 10, 14);

	const FGSTN_StepSnapshot& Shared = Subsystem->GetSnapshot();
	const FGSTN_SnapshotEntry* VictimNow = Shared.Find(VictimId);
	TestNotNull(TEXT("the shared snapshot holds the victim"), VictimNow);
	if (!VictimNow)
	{
		return false;
	}
	TestEqual(TEXT("the shared snapshot is the present: x"), VictimNow->Transform.GetLocation().X, 140.0);

	FGSTN_StepSnapshot Overlay;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 10 * LagStepMs, *Subsystem, NoPose, Overlay);

	const FGSTN_SnapshotEntry* VictimThen = Overlay.Find(VictimId);
	TestNotNull(TEXT("the overlay holds the victim"), VictimThen);
	if (VictimThen)
	{
		TestEqual(TEXT("the overlay shows the victim where it was"), VictimThen->Transform.GetLocation().X, 100.0);
		TestEqual(TEXT("and its damage percent then"), VictimThen->Reaction.GetDamagePercent(), 100.f);
	}
	// The shared snapshot, which every other attacker and every victim step reads, did not move
	TestEqual(TEXT("the shared snapshot is untouched: x"), Subsystem->GetSnapshot().Find(VictimId)->Transform.GetLocation().X, 140.0);
	TestEqual(TEXT("the shared snapshot is untouched: percent"), Subsystem->GetSnapshot().Find(VictimId)->Reaction.GetDamagePercent(), 140.f);
	TestEqual(TEXT("no snapshot was rebuilt"), Subsystem->GetSnapshotBuildCount(), 5);

	// The attacker's own entry is its present: only the others are in the past
	TestEqual(TEXT("the attacker's own entry is the shared one"), Overlay.Find(AttackerId)->Transform.GetLocation().X, Shared.Find(AttackerId)->Transform.GetLocation().X);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompReactionRewoundTest, "GSTNCombat.NP.Hits.LagComp.ReactionStateRewoundWithTransform", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompReactionRewoundTest::RunTest(const FString& Parameters)
{
	UGSTN_CombatWorldSubsystem* Subsystem = NewObject<UGSTN_CombatWorldSubsystem>(GetTransientPackage());
	FLagFakeSource Attacker, Victim;
	Subsystem->RegisterEntity(AttackerId, Attacker, nullptr, FGenericTeamId(1), nullptr);
	Subsystem->RegisterEntity(VictimId, Victim, nullptr, FGenericTeamId(2), nullptr);
	Subsystem->RequestHistory(250);
	// The victim enters hitstop on frame 13
	PlayFrames(*Subsystem, Victim, 10, 15, 13);
	const FGSTN_StepSnapshot& Shared = Subsystem->GetSnapshot();

	FGSTN_StepSnapshot Before;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 12 * LagStepMs, *Subsystem, NoPose, Before);
	FGSTN_StepSnapshot After;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 13 * LagStepMs, *Subsystem, NoPose, After);

	TestFalse(TEXT("frame 12: not in hitstop"), Before.Find(VictimId)->bInHitstop);
	TestFalse(TEXT("frame 12: the reaction flag says so too"), Before.Find(VictimId)->Reaction.HasFlag(GSTNVictimReactionFlags::InHitstop));
	TestEqual(TEXT("frame 12: percent"), Before.Find(VictimId)->Reaction.GetDamagePercent(), 120.f);
	TestEqual(TEXT("frame 12: x"), Before.Find(VictimId)->Transform.GetLocation().X, 120.0);
	TestTrue(TEXT("frame 13: in hitstop"), After.Find(VictimId)->bInHitstop);
	TestEqual(TEXT("frame 13: percent"), After.Find(VictimId)->Reaction.GetDamagePercent(), 130.f);
	TestEqual(TEXT("frame 13: x"), After.Find(VictimId)->Transform.GetLocation().X, 130.0);

	// Between two frames the transform blends and the discrete state keeps the earlier frame's value
	FGSTN_StepSnapshot Between;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 12.5f * LagStepMs, *Subsystem, NoPose, Between);
	TestEqual(TEXT("between 12 and 13: x blends"), Between.Find(VictimId)->Transform.GetLocation().X, 125.0, 0.01);
	TestEqual(TEXT("between 12 and 13: the percent is frame 12's"), Between.Find(VictimId)->Reaction.GetDamagePercent(), 120.f);
	TestFalse(TEXT("between 12 and 13: still not in hitstop"), Between.Find(VictimId)->bInHitstop);

	// The pose the fork's rewind gives wins over the ring's blend; the reaction still comes from the ring
	FGSTN_StepSnapshot Provided;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 13 * LagStepMs, *Subsystem, [](int32 Id, FTransform& Out) { Out = FTransform(FVector(999.0, 0.0, 0.0)); return Id == VictimId; }, Provided);
	TestEqual(TEXT("the provided pose is used"), Provided.Find(VictimId)->Transform.GetLocation().X, 999.0);
	TestTrue(TEXT("and the reaction is still the ring's"), Provided.Find(VictimId)->bInHitstop);
	TestEqual(TEXT("the attacker is never given a provided pose"), Provided.Find(AttackerId)->Transform.GetLocation().X, Shared.Find(AttackerId)->Transform.GetLocation().X);

	// A time before the ring is the oldest record
	FGSTN_StepSnapshot Early;
	GSTNLagComp::BuildOverlay(Shared, AttackerId, 0.f, *Subsystem, NoPose, Early);
	TestEqual(TEXT("before the ring: the oldest record"), Early.Find(VictimId)->Transform.GetLocation().X, 100.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompHostNeverRewindsTest, "GSTNCombat.NP.Hits.LagComp.HostNeverRewinds", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompHostNeverRewindsTest::RunTest(const FString& Parameters)
{
	UGSTN_CombatRules* Rules = NewObject<UGSTN_CombatRules>(GetTransientPackage());
	Rules->bUseLagCompensation = true;
	Rules->MaxRewindMs = 400;
	Rules->MaxRewindMsPvP = 200;

	// Who rewinds is the handshake's flag (bRemoteView of the revision's table set), not a network role
	TestTrue(TEXT("a player the handshake marked as remote rewinds"), GSTNLagComp::ShouldRewind(true, Rules));
	// The listen-server host's own pawn and AI get the flag false: they hit the present they show
	TestFalse(TEXT("flag false (host pawn, AI): no rewind"), GSTNLagComp::ShouldRewind(false, Rules));
	TestFalse(TEXT("no rules, no rewind"), GSTNLagComp::ShouldRewind(true, nullptr));

	Rules->bUseLagCompensation = false;
	TestFalse(TEXT("rules that switch it off"), GSTNLagComp::ShouldRewind(true, Rules));
	Rules->bUseLagCompensation = true;
	Rules->MaxRewindMsPvP = 0;
	TestFalse(TEXT("a PvP window of 0 ms rewinds no fighter"), GSTNLagComp::ShouldRewind(true, Rules));
	Rules->MaxRewindMsPvP = 200;
	Rules->MaxRewindMs = 0;
	TestFalse(TEXT("a ring of 0 ms rewinds nothing"), GSTNLagComp::ShouldRewind(true, Rules));
	return true;
}

// Owner decision 4A: the rewind time comes from the view context of the command being simulated and the step's own time, nothing else
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompDelayFromCommandTest, "GSTNCombat.NP.Hits.LagComp.DelayFromCommand", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompDelayFromCommandTest::RunTest(const FString& Parameters)
{
	FGSTN_InputCmd Cmd;
	Cmd.ViewContext = FGSTN_InputViewContext::FromDelayMs(112);
	TestEqual(TEXT("the command's delay is subtracted from the step's time"), GSTNLagComp::RewindTimeOfCommand(1600.f, Cmd.ViewContext, 200), 1488.f);
	TestEqual(TEXT("a command at the present rewinds nothing"), GSTNLagComp::RewindTimeOfCommand(1600.f, FGSTN_InputViewContext(), 200), 1600.f);

	// The same command on the same frame gives the same time whatever else is going on: an input-only replay rewinds the same way
	FGSTN_InputCmd Replayed;
	{
		FBitWriter Writer(1024, true);
		FGSTN_InputCmd(Cmd).NetSerialize(FNetSerializeParams(Writer));
		FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
		Replayed.NetSerialize(FNetSerializeParams(Reader));
	}
	TestEqual(TEXT("a replayed command rewinds to the same time"), GSTNLagComp::RewindTimeOfCommand(1600.f, Replayed.ViewContext, 200), 1488.f);

	// And the overlay built at that time shows the victim where the attacker saw it: frames 10..20, 16 ms each, x = frame * 10
	UGSTN_CombatWorldSubsystem* Subsystem = NewObject<UGSTN_CombatWorldSubsystem>(GetTransientPackage());
	FLagFakeSource Attacker, Victim;
	Subsystem->RegisterEntity(AttackerId, Attacker, nullptr, FGenericTeamId(1), nullptr);
	Subsystem->RegisterEntity(VictimId, Victim, nullptr, FGenericTeamId(2), nullptr);
	Subsystem->RequestHistory(400);
	PlayFrames(*Subsystem, Victim, 10, 20);
	FGSTN_InputCmd FourFramesBehind;
	FourFramesBehind.ViewContext = FGSTN_InputViewContext::FromDelayMs(4 * static_cast<int32>(LagStepMs));
	FGSTN_StepSnapshot Overlay;
	GSTNLagComp::BuildOverlay(Subsystem->GetSnapshot(), AttackerId, GSTNLagComp::RewindTimeOfCommand(20 * LagStepMs, FourFramesBehind.ViewContext, 200), *Subsystem, NoPose, Overlay);
	TestEqual(TEXT("4 frames of view delay: the victim of frame 16"), Overlay.Find(VictimId)->Transform.GetLocation().X, 160.0);
	return true;
}

// Owner decision (5A, raised 2026-11-28): a delay past the PvP cap is clamped to it (350 ms), the PvE ring keeps 400 ms
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompDelayOverCapTest, "GSTNCombat.NP.Hits.LagComp.DelayOverCapClamped", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompDelayOverCapTest::RunTest(const FString& Parameters)
{
	UGSTN_CombatRules* Rules = NewObject<UGSTN_CombatRules>(GetTransientPackage());
	TestEqual(TEXT("standard PvE cap and ring: 400 ms"), Rules->MaxRewindMs, 400);
	TestEqual(TEXT("standard PvP cap: 350 ms"), Rules->MaxRewindMsPvP, 350);
	TestEqual(TEXT("the fighters' cap is the PvP one"), Rules->GetFighterRewindCapMs(), 350);

	const FGSTN_InputViewContext Claimed = FGSTN_InputViewContext::FromDelayMs(380);
	TestEqual(TEXT("380 ms claimed, 350 ms applied"), GSTNLagComp::RewindTimeOfCommand(2000.f, Claimed, Rules->GetFighterRewindCapMs()), 1650.f);
	const FGSTN_InputViewContext Huge = FGSTN_InputViewContext::FromDelayMs(60000);
	TestEqual(TEXT("a saturated delay is still only the cap"), GSTNLagComp::RewindTimeOfCommand(2000.f, Huge, Rules->GetFighterRewindCapMs()), 1650.f);
	const FGSTN_InputViewContext Inside = FGSTN_InputViewContext::FromDelayMs(309);
	TestEqual(TEXT("inside the cap the delay stands (309 ms, measured at 60 ms of RTT)"), GSTNLagComp::RewindTimeOfCommand(2000.f, Inside, Rules->GetFighterRewindCapMs()), 1691.f);

	// The PvP cap never reaches past the ring the overlay reads
	Rules->MaxRewindMsPvP = 600;
	TestEqual(TEXT("a PvP cap above the ring is the ring"), Rules->GetFighterRewindCapMs(), 400);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompTimeRoundTripTest, "GSTNCombat.NP.Hits.LagComp.TimeRoundTrip", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompTimeRoundTripTest::RunTest(const FString& Parameters)
{
	// The rates the project uses or used (30, 60 and 62.5 Hz, in milli-Hz): every frame maps to its stamp and back, and a time anywhere
	// between two stamps maps to a frame at most half a step away (plus the sub-ms floor of the stamps)
	for (const int32 RateMilliHz : { 30000, 60000, 62500 })
	{
		const float StepMs = static_cast<float>(FNetworkPredictionSimClock::StepMSExact(RateMilliHz));
		int32 Mismatch = 0;
		float WorstFrames = 0.f;
		for (int32 Frame = 0; Frame < 3600; ++Frame)
		{
			const int32 Stamp = FGSTN_LagCompTime::TimeOfFrame(Frame, RateMilliHz);
			Mismatch += FGSTN_LagCompTime::FrameOfTime(static_cast<float>(Stamp), RateMilliHz) != Frame ? 1 : 0;
			const float Between = static_cast<float>(Stamp) + 0.37f * StepMs;
			const int32 Mapped = FGSTN_LagCompTime::FrameOfTime(Between, RateMilliHz);
			WorstFrames = FMath::Max(WorstFrames, FMath::Abs(Between - static_cast<float>(FGSTN_LagCompTime::TimeOfFrame(Mapped, RateMilliHz))) / StepMs);
		}
		TestEqual(*FString::Printf(TEXT("rate %d mHz: every frame round trips"), RateMilliHz), Mismatch, 0);
		TestTrue(*FString::Printf(TEXT("rate %d mHz: a time between stamps is within half a frame"), RateMilliHz), WorstFrames <= 0.5f + 1.f / StepMs);
	}
	TestEqual(TEXT("frame 30 at 62.5 Hz ends at 480 ms (16 ms steps, the old clock)"), FGSTN_LagCompTime::TimeOfFrame(30, 62500), 480);
	TestEqual(TEXT("frame 60 at 60 Hz ends at exactly 1000 ms"), FGSTN_LagCompTime::TimeOfFrame(60, 60000), 1000);
	TestEqual(TEXT("frame 1 at 60 Hz ends at 16 ms (floor of 16.67)"), FGSTN_LagCompTime::TimeOfFrame(1, 60000), 16);
	TestEqual(TEXT("an hour at 60 Hz has no drift"), FGSTN_LagCompTime::TimeOfFrame(216000, 60000), 3600000);
	TestEqual(TEXT("a rate of 0 maps to no frame"), FGSTN_LagCompTime::FrameOfTime(990.f, 0), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompCapAtMaxRewindTest,"GSTNCombat.NP.Hits.LagComp.CapAtMaxRewind", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompCapAtMaxRewindTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("inside the window the request stands"), GSTNLagComp::ClampRewindTime(1000.f, 900.f, 400), 900.f);
	TestEqual(TEXT("at the edge of the window"), GSTNLagComp::ClampRewindTime(1000.f, 600.f, 400), 600.f);
	TestEqual(TEXT("older than the window: the oldest the rules allow"), GSTNLagComp::ClampRewindTime(1000.f, 100.f, 400), 600.f);
	TestEqual(TEXT("a request in the future is the present"), GSTNLagComp::ClampRewindTime(1000.f, 1200.f, 400), 1000.f);
	TestEqual(TEXT("a window of 0 is the present"), GSTNLagComp::ClampRewindTime(1000.f, 500.f, 0), 1000.f);

	// The ring holds MaxRewindMs of frames (plus a margin), not more
	UGSTN_CombatWorldSubsystem* Subsystem = NewObject<UGSTN_CombatWorldSubsystem>(GetTransientPackage());
	FLagFakeSource Victim;
	Subsystem->RegisterEntity(VictimId, Victim, nullptr, FGenericTeamId(2), nullptr);
	TestFalse(TEXT("no history is kept until a rewinding rules asset asks"), Subsystem->IsRecordingHistory());
	PlayFrames(*Subsystem, Victim, 1, 5);
	TestEqual(TEXT("nothing recorded before the request"), Subsystem->GetNumHistoryRecords(VictimId), 0);

	Subsystem->RequestHistory(400);
	PlayFrames(*Subsystem, Victim, 6, 200);
	const int32 Expected = FMath::CeilToInt32(400.f / LagStepMs) + 8;
	TestEqual(TEXT("the ring is bounded by the window"), Subsystem->GetNumHistoryRecords(VictimId), Expected);

	// A re-simulated frame replaces what was written from it on
	Subsystem->InvalidateSnapshot();
	PlayFrames(*Subsystem, Victim, 190, 190);
	FGSTN_EntityHistoryRecord Newest;
	TestTrue(TEXT("the newest record is readable"), Subsystem->SampleHistory(VictimId, 1.0e9f, Newest, false));
	TestEqual(TEXT("a rollback dropped the frames after it"), Newest.Frame, 190);
	TestEqual(TEXT("and kept the ring bounded"), Subsystem->GetNumHistoryRecords(VictimId) <= Expected, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompPresentationCancelledTest, "GSTNCombat.NP.Hits.LagComp.PresentationCancelledOnCorrection", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompPresentationCancelledTest::RunTest(const FString& Parameters)
{
	FGSTN_HitPresentationTracker Tracker;
	FGSTN_HitPresentationTracker::FDelta Delta;
	FGSTN_HitSyncState Hit;

	Tracker.Update(Hit, true, 10, Delta);
	TestEqual(TEXT("nothing hit: nothing started"), Delta.Started.Num(), 0);

	Hit.AddHitTarget(VictimId, 10, 0);
	Tracker.Update(Hit, true, 10, Delta);
	TestEqual(TEXT("a new target starts one effect"), Delta.Started.Num(), 1);
	Tracker.Update(Hit, true, 10, Delta);
	TestEqual(TEXT("and only once"), Delta.Started.Num(), 0);

	// The authority did not confirm the hit: the corrected state has no target while the same move still runs
	FGSTN_HitSyncState Corrected;
	Tracker.Update(Corrected, true, 10, Delta);
	TestEqual(TEXT("the vanished target cancels its effect"), Delta.Cancelled.Num(), 1);
	TestEqual(TEXT("nothing is left active"), Tracker.GetActive().Num(), 0);

	// A move that ends takes its targets with it: not a correction
	Tracker.Update(Hit, true, 10, Delta);
	Tracker.Update(Corrected, false, 10, Delta);
	TestEqual(TEXT("the end of the move cancels nothing"), Delta.Cancelled.Num(), 0);
	// Nor does another move starting
	Tracker.Update(Hit, true, 10, Delta);
	Tracker.Update(Corrected, true, 40, Delta);
	TestEqual(TEXT("a new move cancels nothing"), Delta.Cancelled.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_HitPredictionGraceTest, "GSTNCombat.NP.Hits.LagComp.PredictionGrace", GSTN_NP_TEST_FLAGS)
bool FGSTN_HitPredictionGraceTest::RunTest(const FString& Parameters)
{
	constexpr double Grace = FGSTN_HitPredictionGrace::DefaultCancelGraceSeconds;
	constexpr double Memory = FGSTN_HitPredictionGrace::DefaultMemorySeconds;
	FGSTN_HitPresentationKey Key;
	Key.VictimId = VictimId;
	Key.TimelineStartFrame = 10;
	Key.HitGroup = 0;
	TArray<FGSTN_HitPresentationKey> Cancelled;

	FGSTN_HitPredictionGrace Rule;
	TestTrue(TEXT("a new key is a new prediction"), Rule.NoteStarted(Key, 1.0) == FGSTN_HitPredictionGrace::EStart::New);
	TestFalse(TEXT("an unknown key has no grace to start"), Rule.NoteVanished(FGSTN_HitPresentationKey(), 1.0, Grace));

	// Vanishes for less than the grace and returns: the same hit
	TestTrue(TEXT("a vanish starts the grace"), Rule.NoteVanished(Key, 2.0, Grace));
	TestFalse(TEXT("a second vanish does not restart it"), Rule.NoteVanished(Key, 2.1, Grace));
	Rule.Update(2.0 + Grace * 0.5, Memory, Cancelled);
	TestEqual(TEXT("inside the grace: no cancel"), Cancelled.Num(), 0);
	TestTrue(TEXT("a key that returns is the same hit"), Rule.NoteStarted(Key, 2.1) == FGSTN_HitPredictionGrace::EStart::Returned);
	Rule.Update(2.0 + Grace * 2.0, Memory, Cancelled);
	TestEqual(TEXT("and the returned key is never cancelled by the old vanish"), Cancelled.Num(), 0);
	TestTrue(TEXT("still known"), Rule.IsKnown(Key));

	// Vanishes and stays away longer than the grace: a cancel, once
	TestTrue(TEXT("vanishes again"), Rule.NoteVanished(Key, 3.0, Grace));
	Rule.Update(3.0 + Grace + 0.01, Memory, Cancelled);
	TestEqual(TEXT("after the grace: one cancel"), Cancelled.Num(), 1);
	TestFalse(TEXT("the cancelled key is forgotten"), Rule.IsKnown(Key));
	Rule.Update(3.0 + Grace + 0.1, Memory, Cancelled);
	TestEqual(TEXT("cancelled once"), Cancelled.Num(), 1);
	TestTrue(TEXT("a key back after its cancel is a new prediction"), Rule.NoteStarted(Key, 4.0) == FGSTN_HitPredictionGrace::EStart::New);

	// Keys not seen for the memory time are forgotten, not cancelled
	Cancelled.Reset();
	Rule.Update(4.0 + Memory - 0.01, Memory, Cancelled);
	TestTrue(TEXT("inside the memory: kept"), Rule.IsKnown(Key));
	Rule.Update(4.0 + Memory + 0.01, Memory, Cancelled);
	TestFalse(TEXT("after the memory: forgotten"), Rule.IsKnown(Key));
	TestEqual(TEXT("forgetting is not a cancel"), Cancelled.Num(), 0);
	TestEqual(TEXT("nothing left"), Rule.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_LagCompCueDedupTest,"GSTNCombat.NP.Hits.LagComp.CueDedupByHitId", GSTN_NP_TEST_FLAGS)
bool FGSTN_LagCompCueDedupTest::RunTest(const FString& Parameters)
{
	const uint32 Id = GSTNHitPresentation::MakeHitId(100, 200, 3, 1);
	TestEqual(TEXT("the id is stable"), Id, GSTNHitPresentation::MakeHitId(100, 200, 3, 1));
	TestNotEqual(TEXT("another victim, another id"), Id, GSTNHitPresentation::MakeHitId(100, 201, 3, 1));
	TestNotEqual(TEXT("another hitbox, another id"), Id, GSTNHitPresentation::MakeHitId(100, 200, 3, 2));

	FGSTN_HitCueDedup Dedup;
	TestFalse(TEXT("no local cue: the real one plays"), Dedup.ConsumeLocal(Id));
	Dedup.NoteLocal(Id, 10);
	TestFalse(TEXT("another hit's real cue plays"), Dedup.ConsumeLocal(Id + 1));
	TestTrue(TEXT("the real cue of a hit already played locally is skipped"), Dedup.ConsumeLocal(Id));
	TestFalse(TEXT("once"), Dedup.ConsumeLocal(Id));

	Dedup.NoteLocal(Id, 10);
	Dedup.Forget(Id);
	TestFalse(TEXT("a cancelled prediction leaves the real cue alone"), Dedup.ConsumeLocal(Id));

	Dedup.NoteLocal(Id, 10);
	Dedup.Prune(10 + FGSTN_HitCueDedup::MaxAgeFrames + 1);
	TestEqual(TEXT("old records are forgotten"), Dedup.Num(), 0);
	return true;
}

#endif
