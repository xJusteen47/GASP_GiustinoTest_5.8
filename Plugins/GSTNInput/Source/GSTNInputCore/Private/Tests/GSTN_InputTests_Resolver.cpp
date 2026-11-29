#include "Tests/GSTN_TestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GSTNTest;

namespace
{
	// A few standard commands as slots of one set.
	FGSTN_InputSlotSpec AttackNeutral() { return Slot(GSTNTestTags::Attack_Neutral, Pattern({ Press(Attack()) })); }
	FGSTN_InputSlotSpec SpecialNeutral() { return Slot(GSTNTestTags::Special_Neutral, Pattern({ Press(Special()) })); }
	FGSTN_InputSlotSpec ComboNeutral() { return Slot(GSTNTestTags::Combo_AttackSpecial_Neutral, Pattern({ Chord(Attack(), Special(), 2) })); }

	FString Describe(const FGSTN_SlotResolution& Resolution)
	{
		return Resolution.SlotIndex == INDEX_NONE ? (Resolution.bDeferredForChord ? FString(TEXT("deferred")) : FString(TEXT("none"))) : FString::FromInt(Resolution.SlotIndex);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverSpecificityTest, "GSTNInput.Core.Input.Resolver.Specificity", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverSpecificityTest::RunTest(const FString& Parameters)
{
	using namespace GSTN_DirectionMasks;
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();

	// The same tier (attack): the more demanding pattern wins.
	const TArray<FGSTN_InputSlotSpec> Slots = {
		Slot(GSTNTestTags::Attack_Neutral, Pattern({ Press(Attack()) })),
		Slot(GSTNTestTags::Attack_Directional, Pattern({ Press(Attack()), Direction(EGSTN_DirectionSpace::Facing, AnyTilted, EGSTN_StickZone::Tilt) })),
		Slot(GSTNTestTags::Attack_CrouchDirectional, Pattern({ Step({ Motion(EGSTN_DirectionSpace::Facing, { FacingBack, FacingForward }) }), Step({ Press(Attack()) }) })),
	};

	TestEqual(TEXT("motion + A beats direction + A"), ResolveSlots(Slots, PlayTo(*this, TEXT("0:2t 3:8t 5:+A"), *Settings), *Settings).SlotIndex, 2);
	TestEqual(TEXT("direction + A beats A"), ResolveSlots(Slots, PlayTo(*this, TEXT("0:8t 5:+A"), *Settings), *Settings).SlotIndex, 1);
	TestEqual(TEXT("A alone"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 0);
	TestEqual(TEXT("nothing pressed"), ResolveSlots(Slots, PlayTo(*this, TEXT("0:8t 5:5"), *Settings), *Settings).SlotIndex, static_cast<int32>(INDEX_NONE));

	// Equal rank: the slot order decides (the validator reports such ties).
	const TArray<FGSTN_InputSlotSpec> Tie = { AttackNeutral(), Slot(GSTNTestTags::Attack_Directional, Pattern({ Press(Attack()) })) };
	TestEqual(TEXT("equal rank goes to the first slot"), ResolveSlots(Tie, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 0);

	// The manual offset breaks it the other way.
	TArray<FGSTN_InputSlotSpec> Offset = Tie;
	Offset[1].PriorityOffset = 1;
	TestEqual(TEXT("offset raises the second slot"), ResolveSlots(Offset, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverConsumptionTest, "GSTNInput.Core.Input.Resolver.Consumption", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverConsumptionTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral() };

	// A held press: it fires once, the next frame nothing is left to fire, even though the button is still down.
	FGSTN_InputScript Script(GSTNTest::ButtonTags());
	FString Error;
	FGSTN_InputHistory History;
	TestTrue(TEXT("script"), Script.Parse(TEXT("5:+A"), Error) && Script.Advance(History, *Settings, 5));
	const FGSTN_SlotResolution First = ResolveSlots(Slots, History, *Settings);
	TestEqual(TEXT("fires"), First.SlotIndex, 0);
	ConsumeEvents(History, First);
	TestTrue(TEXT("next frame"), Script.Advance(History, *Settings, 6));
	TestEqual(TEXT("a consumed press does not fire again"), ResolveSlots(Slots, History, *Settings).SlotIndex, static_cast<int32>(INDEX_NONE));
	TestTrue(TEXT("much later, still held"), Script.Advance(History, *Settings, 40));
	TestEqual(TEXT("not even through the hold buffer"), ResolveSlots(Slots, History, *Settings).SlotIndex, static_cast<int32>(INDEX_NONE));

	// Without consuming it would have fired again.
	FGSTN_InputHistory Unconsumed = PlayTo(*this, TEXT("5:+A"), *Settings, 6);
	TestEqual(TEXT("an unconsumed press fires on the next frame too"), ResolveSlots(Slots, Unconsumed, *Settings).SlotIndex, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverUnavailableTest, "GSTNInput.Core.Input.Resolver.Unavailable", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverUnavailableTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const FGSTN_InputHistory History = PlayTo(*this, TEXT("5:+A"), *Settings);

	// Slot 0 is the higher command (a special on the same button), slot 1 the plain one.
	TArray<FGSTN_InputSlotSpec> Slots = { Slot(GSTNTestTags::Special_Neutral, Pattern({ Press(Attack()) })), AttackNeutral() };
	const auto OnlyTheSecond = [](int32 Index) { return Index == 1; };

	// The higher command cannot execute: it keeps its press, nothing below it fires.
	TestEqual(TEXT("the plain command cannot steal the press"), ResolveSlots(Slots, History, *Settings, OnlyTheSecond).SlotIndex, static_cast<int32>(INDEX_NONE));

	// With fall through, the plain command takes over.
	Slots[0].bFallThroughWhenUnavailable = true;
	TestEqual(TEXT("fall through"), ResolveSlots(Slots, History, *Settings, OnlyTheSecond).SlotIndex, 1);

	// And when the higher command can execute, it wins.
	TestEqual(TEXT("available"), ResolveSlots(Slots, History, *Settings).SlotIndex, 0);

	// CanExecute is asked once per slot, never for a slot that did not match.
	TArray<int32> Asked;
	ResolveSlots(Slots, PlayTo(*this, TEXT("5:+C"), *Settings), *Settings, [&Asked](int32 Index) { Asked.Add(Index); return true; });
	TestEqual(TEXT("no slot matched, nobody asked"), Asked.Num(), 0);
	Asked.Reset();
	ResolveSlots(Slots, History, *Settings, [&Asked](int32 Index) { Asked.Add(Index); return false; });
	TestEqual(TEXT("both asked once"), Asked.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverReservationTest, "GSTNInput.Core.Input.Resolver.ReservationUsesOlderPress", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverReservationTest::RunTest(const FString& Parameters)
{
	// Two presses of A are buffered. The higher slot cannot execute and reserves the newest; the lower slot may still use the older.
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const FGSTN_InputHistory History = PlayTo(*this, TEXT("4:*A 5:*A"), *Settings);
	const TArray<FGSTN_InputSlotSpec> Slots = { Slot(GSTNTestTags::Special_Neutral, Pattern({ Press(Attack()) })), AttackNeutral() };

	const FGSTN_SlotResolution Resolution = ResolveSlots(Slots, History, *Settings, [](int32 Index) { return Index == 1; });
	TestEqual(TEXT("the lower slot uses the older press"), Resolution.SlotIndex, 1);
	if (Resolution.SlotIndex == 1)
	{
		TestEqual(TEXT("it is the press of frame 4"), Resolution.Match.StepAnchors.Last(), 4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverBindingContextTest, "GSTNInput.Core.Input.Resolver.ContextThroughBindings", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverBindingContextTest::RunTest(const FString& Parameters)
{
	// Slots have no context: whether a command can start here is CanExecute's business, answered from its bindings.
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral(), SpecialNeutral() };

	// The attack has a grounded binding only, the special an airborne one only.
	FGSTN_TagRequirements AttackBinding;
	AttackBinding.RequireTags.AddTag(GSTNInputTags::Context_Grounded.GetTag());
	FGSTN_TagRequirements SpecialBinding;
	SpecialBinding.RequireTags.AddTag(GSTNInputTags::Context_Airborne.GetTag());
	const FGSTN_TagRequirements* Bindings[] = { &AttackBinding, &SpecialBinding };

	const auto Resolve = [&](const FGameplayTag& Context, const TCHAR* Notation)
	{
		FGameplayTagContainer ContextTags;
		ContextTags.AddTag(Context);
		return ResolveSlots(Slots, PlayTo(*this, Notation, *Settings), *Settings, [&](int32 Index) { return Bindings[Index]->IsSatisfiedBy(ContextTags); }).SlotIndex;
	};
	const FGameplayTag Grounded = GSTNInputTags::Context_Grounded.GetTag();
	const FGameplayTag Airborne = GSTNInputTags::Context_Airborne.GetTag();

	// Pressed together the special wins by tier, but it has no binding on the ground: it keeps its press and the attack,
	// whose press is not the special's, goes ahead.
	TestEqual(TEXT("grounded: the special has no binding, the attack comes out"), Resolve(Grounded, TEXT("5:+A 5:+C")), 0);
	TestEqual(TEXT("airborne: the special comes out"), Resolve(Airborne, TEXT("5:+A 5:+C")), 1);
	TestEqual(TEXT("airborne: the attack alone has no binding"), Resolve(Airborne, TEXT("5:+A")), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("grounded: the attack alone"), Resolve(Grounded, TEXT("5:+A")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverTiersTest, "GSTNInput.Core.Input.Resolver.TiersAndPressGroups", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverTiersTest::RunTest(const FString& Parameters)
{
	using namespace GSTN_DirectionMasks;
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral(), SpecialNeutral() };
	const auto Winner = [&](const TCHAR* Notation) { return ResolveSlots(Slots, PlayTo(*this, Notation, *Settings), *Settings).SlotIndex; };

	// Pressed together, or one frame apart: the special (higher tier).
	TestEqual(TEXT("attack and special together"), Winner(TEXT("5:+A 5:+C")), 1);
	TestEqual(TEXT("special one frame after the attack"), Winner(TEXT("5:+A 6:+C")), 1);
	TestEqual(TEXT("attack one frame after the special"), Winner(TEXT("5:+C 6:+A")), 1);

	// Further apart than the press group (2 frames): the most recent press competes alone.
	TestEqual(TEXT("attack 4 frames after the special: the attack"), Winner(TEXT("5:+C 9:+A")), 0);
	TestEqual(TEXT("special 4 frames after the attack: the special"), Winner(TEXT("5:+A 9:+C")), 1);

	Settings->BufferConflictPolicy = EGSTN_BufferConflictPolicy::HighestPriority;
	TestEqual(TEXT("HighestPriority: the older special beats the newer attack"), Winner(TEXT("5:+C 9:+A")), 1);
	Settings->BufferConflictPolicy = EGSTN_BufferConflictPolicy::Oldest;
	TestEqual(TEXT("Oldest: the older press competes alone"), Winner(TEXT("5:+A 9:+C")), 0);
	Settings->BufferConflictPolicy = EGSTN_BufferConflictPolicy::MostRecent;

	// A tier beats the pattern: a crouch-directional attack loses to a neutral special.
	const TArray<FGSTN_InputSlotSpec> CrouchSlots = {
		Slot(GSTNTestTags::Attack_CrouchDirectional, Pattern({ Press(Attack()), Hold(Crouch()), Direction(EGSTN_DirectionSpace::Facing, AnyTilted, EGSTN_StickZone::Tilt) })),
		SpecialNeutral() };
	TestEqual(TEXT("tier before specificity"), ResolveSlots(CrouchSlots, PlayTo(*this, TEXT("0:+D 0:8t 5:+A 5:+C"), *Settings), *Settings).SlotIndex, 1);
	TestEqual(TEXT("without the special, the crouch attack"), ResolveSlots(CrouchSlots, PlayTo(*this, TEXT("0:+D 0:8t 5:+A"), *Settings), *Settings).SlotIndex, 0);

	// The chord command beats both single buttons.
	const TArray<FGSTN_InputSlotSpec> WithCombo = { AttackNeutral(), SpecialNeutral(), ComboNeutral() };
	TestEqual(TEXT("chord command"), ResolveSlots(WithCombo, PlayTo(*this, TEXT("5:+A 5:+C"), *Settings), *Settings).SlotIndex, 2);
	TestEqual(TEXT("chord command with the buttons a frame apart"), ResolveSlots(WithCombo, PlayTo(*this, TEXT("5:+A 6:+C"), *Settings), *Settings).SlotIndex, 2);
	TestEqual(TEXT("one button is still its own command"), ResolveSlots(WithCombo, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverLoserConsumptionTest, "GSTNInput.Core.Input.Resolver.LoserConsumption", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverLoserConsumptionTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral(), SpecialNeutral() };

	// Attack and special together: the special fires and the attack press goes with it.
	FGSTN_InputHistory History = PlayTo(*this, TEXT("5:+A 5:+C"), *Settings);
	const FGSTN_SlotResolution Resolution = ResolveSlots(Slots, History, *Settings);
	TestEqual(TEXT("special wins"), Resolution.SlotIndex, 1);
	TestEqual(TEXT("both presses are consumed"), Resolution.EventsToConsume.Num(), 2);
	ConsumeEvents(History, Resolution);
	TestEqual(TEXT("the losing attack does not come out later"), ResolveSlots(Slots, History, *Settings).SlotIndex, static_cast<int32>(INDEX_NONE));

	// A press of a button that is not exclusive (jump) in the same group is left alone and fires on its own next.
	const TArray<FGSTN_InputSlotSpec> WithJump = { AttackNeutral(), Slot(GSTNTestTags::Attack_Directional, Pattern({ Press(Jump()) })) };
	FGSTN_InputHistory Both = PlayTo(*this, TEXT("5:+A 5:+F"), *Settings);
	const FGSTN_SlotResolution First = ResolveSlots(WithJump, Both, *Settings);
	TestEqual(TEXT("the first slot wins the tie"), First.SlotIndex, 0);
	TestEqual(TEXT("only the attack press is consumed"), First.EventsToConsume.Num(), 1);
	ConsumeEvents(Both, First);
	TestEqual(TEXT("the jump press is still there"), ResolveSlots(WithJump, Both, *Settings).SlotIndex, 1);

	// A press older than the group stays buffered: it is not a loser of this group.
	FGSTN_InputHistory Older = PlayTo(*this, TEXT("5:+C 9:+A"), *Settings);
	const FGSTN_SlotResolution Attack = ResolveSlots(Slots, Older, *Settings);
	TestEqual(TEXT("the recent attack"), Attack.SlotIndex, 0);
	TestEqual(TEXT("the old special press is not consumed"), Attack.EventsToConsume.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverPressYieldTest, "GSTNInput.Core.Input.Resolver.PressYield", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverPressYieldTest::RunTest(const FString& Parameters)
{
	// Owner 2026-11-29: jump + attack (or strong) pressed together = the jump, and the attack press stays buffered for the aerial on the next frame
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral(), Slot(GSTNTestTags::Strong_Neutral, Pattern({ Press(Strong()) })), SpecialNeutral(),
		Slot(GSTNTestTags::Movement_Jump, Pattern({ Press(Jump()) })) };
	const int32 AttackSlot = 0, StrongSlot = 1, SpecialSlot = 2, JumpSlot = 3;

	// Without a rule: the attack wins by tier, as before
	TestEqual(TEXT("no rule: the attack"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A 5:+F"), *Settings), *Settings).SlotIndex, AttackSlot);

	FGSTN_PressYieldRule Rule;
	Rule.Yielding.AddTag(GSTNTestTags::Attack);
	Rule.Yielding.AddTag(GSTNTestTags::Strong);
	Rule.YieldTo.AddTag(GSTNTestTags::Movement_Jump);
	Settings->PressYieldRules = { Rule };

	// Together: the jump this frame, the attack press is not consumed and fires on the next frame
	const auto JumpThenAerial = [&](const TCHAR* Label, const TCHAR* Notation, int32 ExpectedNext)
	{
		FGSTN_InputScript Script(GSTNTest::ButtonTags());
		FString Error;
		FGSTN_InputHistory History;
		TestTrue(FString::Printf(TEXT("%s: script"), Label), Script.Parse(Notation, Error) && Script.Advance(History, *Settings, Script.GetLastFrame()));
		const FGSTN_SlotResolution First = ResolveSlots(Slots, History, *Settings);
		TestEqual(FString::Printf(TEXT("%s: the jump first"), Label), First.SlotIndex, JumpSlot);
		TestEqual(FString::Printf(TEXT("%s: only the jump press is consumed"), Label), First.EventsToConsume.Num(), 1);
		ConsumeEvents(History, First);
		TestTrue(FString::Printf(TEXT("%s: next frame"), Label), Script.Advance(History, *Settings, Script.GetLastFrame() + 1));
		TestEqual(FString::Printf(TEXT("%s: then the kept press"), Label), ResolveSlots(Slots, History, *Settings).SlotIndex, ExpectedNext);
	};
	JumpThenAerial(TEXT("attack + jump"), TEXT("5:+A 5:+F"), AttackSlot);
	JumpThenAerial(TEXT("strong + jump"), TEXT("5:+B 5:+F"), StrongSlot);
	JumpThenAerial(TEXT("both buffered (a lock), one frame apart"), TEXT("5:+A 6:+F"), AttackSlot);

	// The jump cannot start (no air jump left): the attack keeps the frame
	TestEqual(TEXT("jump unavailable: the attack"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A 5:+F"), *Settings), *Settings,
		[=](int32 Index) { return Index != JumpSlot; }).SlotIndex, AttackSlot);

	// A special does not yield: it beats the jump and the attack as before
	TestEqual(TEXT("special + jump: the special"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+C 5:+F"), *Settings), *Settings).SlotIndex, SpecialSlot);

	// Outside the press group the jump does not steal anything: the newest press competes alone
	TestEqual(TEXT("attack 4 frames after the jump: the attack"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+F 9:+A"), *Settings), *Settings).SlotIndex, AttackSlot);

	// Without "keep" the attack press goes with the jump like any loser
	Settings->PressYieldRules[0].bKeepYieldedPress = false;
	FGSTN_InputHistory Dropped = PlayTo(*this, TEXT("5:+A 5:+F"), *Settings);
	const FGSTN_SlotResolution Jump = ResolveSlots(Slots, Dropped, *Settings);
	TestEqual(TEXT("no keep: the jump"), Jump.SlotIndex, JumpSlot);
	TestEqual(TEXT("no keep: both presses consumed"), Jump.EventsToConsume.Num(), 2);

	// A contributed rule works like a listed one, and its removal restores the tier order
	Settings->PressYieldRules.Reset();
	Rule.bKeepYieldedPress = true;
	Settings->SetYieldContribution(TEXT("Test"), { Rule });
	TestEqual(TEXT("contributed rule: the jump"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A 5:+F"), *Settings), *Settings).SlotIndex, JumpSlot);
	Settings->RemoveContribution(TEXT("Test"));
	TestEqual(TEXT("removed: the attack"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A 5:+F"), *Settings), *Settings).SlotIndex, AttackSlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverChordGraceTest, "GSTNInput.Core.Input.Resolver.ChordGrace", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverChordGraceTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	TArray<FGSTN_InputSlotSpec> Slots = { AttackNeutral(), ComboNeutral() };

	// Off by default: the attack fires at once.
	TestEqual(TEXT("grace off"), ResolveSlots(Slots, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 0);

	// On for the attack slot: it waits ChordGraceFrames (3) for the second button.
	Slots[0].ChordGrace = EGSTN_OverrideBool::On;
	const auto Resolve = [&](const TCHAR* Notation, int32 Now) { return Describe(ResolveSlots(Slots, PlayTo(*this, Notation, *Settings, Now), *Settings)); };
	TestEqual(TEXT("press frame"), Resolve(TEXT("5:+A"), 5), FString(TEXT("deferred")));
	TestEqual(TEXT("one frame later"), Resolve(TEXT("5:+A"), 6), FString(TEXT("deferred")));
	TestEqual(TEXT("two frames later"), Resolve(TEXT("5:+A"), 7), FString(TEXT("deferred")));
	TestEqual(TEXT("grace over: the attack alone"), Resolve(TEXT("5:+A"), 8), FString(TEXT("0")));

	// The second button inside the grace turns it into the chord command.
	TestEqual(TEXT("the chord completes"), Resolve(TEXT("5:+A 6:+C"), 6), FString(TEXT("1")));
	TestEqual(TEXT("the chord completes on the same frame"), Resolve(TEXT("5:+A 5:+C"), 5), FString(TEXT("1")));

	// Grace by default in the settings.
	Slots[0].ChordGrace = EGSTN_OverrideBool::Default;
	Settings->bChordGraceByDefault = true;
	TestEqual(TEXT("grace on by the settings"), Resolve(TEXT("5:+A"), 5), FString(TEXT("deferred")));
	Slots[0].ChordGrace = EGSTN_OverrideBool::Off;
	TestEqual(TEXT("the slot opts out"), Resolve(TEXT("5:+A"), 5), FString(TEXT("0")));

	// A button that is in no chord is never delayed.
	Slots[0].ChordGrace = EGSTN_OverrideBool::On;
	const TArray<FGSTN_InputSlotSpec> Lonely = { Slots[0] };
	TestEqual(TEXT("no chord, no wait"), ResolveSlots(Lonely, PlayTo(*this, TEXT("5:+A"), *Settings), *Settings).SlotIndex, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverDeterminismTest, "GSTNInput.Core.Input.Resolver.Determinism", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverDeterminismTest::RunTest(const FString& Parameters)
{
	using namespace GSTN_DirectionMasks;
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Slots = {
		AttackNeutral(), SpecialNeutral(), ComboNeutral(),
		Slot(GSTNTestTags::Attack_Directional, Pattern({ Press(Attack()), Direction(EGSTN_DirectionSpace::Facing, AnyTilted, EGSTN_StickZone::Tilt) })),
		Slot(GSTNTestTags::Attack_CrouchDirectional, Pattern({ Step({ Motion(EGSTN_DirectionSpace::Facing, { FacingBack, FacingForward }) }), Step({ Press(Attack()) }) })),
	};

	// Resolve and consume every frame of a busy session; fork it halfway (history and script are plain values) and play the
	// rest on both copies, which must give the same decisions: the stand-in for a rollback and re-simulation.
	FGSTN_InputScript Script(GSTNTest::ButtonTags());
	FString Error;
	TestTrue(TEXT("script parses"), Script.Parse(TEXT("0:2t 3:8t 5:+A 8:+C 9:-A 12:*A 13:6t 14:+A 15:*B 18:-A 20:-C 22:*C 25:5 26:*A"), Error));

	const auto PlayFrames = [&](FGSTN_InputScript& PlayedScript, FGSTN_InputHistory& History, int32 From, int32 To)
	{
		FString Log;
		for (int32 Frame = From; Frame <= To; ++Frame)
		{
			if (!PlayedScript.Advance(History, *Settings, Frame))
			{
				AddError(TEXT("the script is invalid"));
				break;
			}
			const FGSTN_SlotResolution Resolution = ResolveSlots(Slots, History, *Settings);
			ConsumeEvents(History, Resolution);
			Log += FString::Printf(TEXT("%d:%s "), Frame, *Describe(Resolution));
		}
		return Log;
	};

	FGSTN_InputHistory History;
	const FString FirstHalf = PlayFrames(Script, History, 0, 9);
	FGSTN_InputHistory ForkHistory = History;
	FGSTN_InputScript ForkScript = Script;
	const FString Original = PlayFrames(Script, History, 10, 30);
	const FString Replayed = PlayFrames(ForkScript, ForkHistory, 10, 30);
	TestEqual(TEXT("the forked session decides the same"), Replayed, Original);
	TestTrue(TEXT("both histories end equal"), History == ForkHistory);
	TestTrue(TEXT("something fired"), (FirstHalf + Original).Contains(TEXT(":0 ")) || (FirstHalf + Original).Contains(TEXT(":4 ")));
	return true;
}

namespace
{
	/**
	 * Plays Notation frame by frame like the simulator does (append, resolve, consume) and returns the frames on which a
	 * command came out.
	 */
	TArray<int32> FireFrames(FAutomationTestBase& Test, const TArray<FGSTN_InputSlotSpec>& Slots, const TCHAR* Notation, int32 LastFrame, const UGSTN_InputSettings& Settings)
	{
		FGSTN_InputScript Script(GSTNTest::ButtonTags());
		FString Error;
		const bool bParsed = Script.Parse(Notation, Error);
		Test.TestTrue(*FString::Printf(TEXT("script parses: %s (%s)"), Notation, *Error), bParsed);

		TArray<int32> Fired;
		FGSTN_InputHistory History;
		for (int32 Frame = 0; Frame <= LastFrame; ++Frame)
		{
			Script.Advance(History, Settings, Frame);
			const FGSTN_SlotResolution Resolution = ResolveSlots(Slots, History, Settings);
			if (Resolution.SlotIndex != INDEX_NONE)
			{
				Fired.Add(Frame);
				ConsumeEvents(History, Resolution);
			}
		}
		return Fired;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverStickOnlyMotionTest, "GSTNInput.Core.Input.Resolver.StickOnlyMotionFiresOnce", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverStickOnlyMotionTest::RunTest(const FString& Parameters)
{
	using namespace GSTN_DirectionMasks;
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const int32 Buffer = Settings->DefaultBufferFrames;

	// A double tap dash: back then forward, no button. Nothing to consume but the anchor itself.
	const TArray<FGSTN_InputSlotSpec> Slots = { Slot(GSTNTestTags::Attack_Neutral,
		Pattern({ Motion(EGSTN_DirectionSpace::Facing, { FromDirection(EGSTN_StickDirection::Down), FromDirection(EGSTN_StickDirection::Up) }) })) };

	// The anchor is frame 4. It stays inside the time buffer for Buffer + 1 more frames and must fire on the first only.
	const TArray<int32> Once = FireFrames(*this, Slots, TEXT("0:2t 4:8t"), 4 + Buffer + 1, *Settings);
	TestEqual(TEXT("the motion fires exactly once across its buffer"), Once.Num(), 1);
	TestTrue(TEXT("on the frame it is completed"), Once.Num() == 1 && Once[0] == 4);

	// A later, fresh motion has a newer anchor and fires again.
	const TArray<int32> Twice = FireFrames(*this, Slots, TEXT("0:2t 4:8t 20:2t 24:8t"), 24 + Buffer + 1, *Settings);
	TestEqual(TEXT("a fresh motion fires again"), Twice.Num(), 2);
	TestTrue(TEXT("on its own completion frame"), Twice.Num() == 2 && Twice[0] == 4 && Twice[1] == 24);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverStickOnlySpinTest, "GSTNInput.Core.Input.Resolver.StickOnlySpinFiresOnce", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverStickOnlySpinTest::RunTest(const FString& Parameters)
{
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const int32 Buffer = Settings->DefaultBufferFrames;
	const TArray<FGSTN_InputSlotSpec> Slots = { Slot(GSTNTestTags::Attack_Neutral, Pattern({ Spin(EGSTN_SpinRotation::Either) })) };

	// A full turn in 16 frames (a sector every 2), completed at frame 16.
	FString Turn;
	for (int32 Step = 0; Step <= 8; ++Step)
	{
		Turn += FString::Printf(TEXT("%d:@%d "), Step * 2, (Step * 45) % 360);
	}
	const TArray<int32> Once = FireFrames(*this, Slots, *Turn, 16 + Buffer + 1, *Settings);
	TestEqual(TEXT("the spin fires exactly once across its buffer"), Once.Num(), 1);
	TestTrue(TEXT("on the frame it is completed"), Once.Num() == 1 && Once[0] == 16);

	// The stick goes back to neutral and turns again: a second spin, a second fire.
	FString TwoTurns = Turn + TEXT("18:5 ");
	for (int32 Step = 0; Step <= 8; ++Step)
	{
		TwoTurns += FString::Printf(TEXT("%d:@%d "), 40 + Step * 2, (Step * 45) % 360);
	}
	const TArray<int32> Twice = FireFrames(*this, Slots, *TwoTurns, 56 + Buffer + 1, *Settings);
	TestEqual(TEXT("a fresh spin fires again"), Twice.Num(), 2);
	TestTrue(TEXT("on its own completion frame"), Twice.Num() == 2 && Twice[0] == 16 && Twice[1] == 56);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_ResolverStickAnchorMarkTest, "GSTNInput.Core.Input.Resolver.StickAnchorMark", GSTN_CORE_TEST_FLAGS)
bool FGSTN_ResolverStickAnchorMarkTest::RunTest(const FString& Parameters)
{
	using namespace GSTN_DirectionMasks;
	const TStrongObjectPtr<UGSTN_InputSettings> Settings = MakeSettings();
	const TArray<FGSTN_InputSlotSpec> Motions = { Slot(GSTNTestTags::Attack_Neutral,
		Pattern({ Motion(EGSTN_DirectionSpace::Facing, { FromDirection(EGSTN_StickDirection::Down), FromDirection(EGSTN_StickDirection::Up) }) })) };

	// Only a stick anchor is marked: a press has its own consumption and leaves the mark alone.
	FGSTN_InputHistory Pressed = PlayTo(*this, TEXT("5:+A"), *Settings);
	const FGSTN_SlotResolution PressResolution = ResolveSlots({ AttackNeutral() }, Pressed, *Settings);
	TestEqual(TEXT("a press resolves"), PressResolution.SlotIndex, 0);
	TestEqual(TEXT("a press has no stick anchor"), PressResolution.Match.TerminalStickAnchor, static_cast<int32>(INDEX_NONE));
	ConsumeEvents(Pressed, PressResolution);
	TestEqual(TEXT("and marks no stick"), Pressed.GetLastConsumedStickFrame(), static_cast<int32>(FGSTN_InputHistory::AncientFrame));

	FGSTN_InputHistory Moved = PlayTo(*this, TEXT("0:2t 4:8t"), *Settings);
	const FGSTN_SlotResolution MotionResolution = ResolveSlots(Motions, Moved, *Settings);
	TestEqual(TEXT("a motion resolves"), MotionResolution.SlotIndex, 0);
	TestEqual(TEXT("its stick anchor"), MotionResolution.Match.TerminalStickAnchor, 4);
	ConsumeEvents(Moved, MotionResolution);
	TestEqual(TEXT("is marked consumed"), Moved.GetLastConsumedStickFrame(), 4);

	// A command that cannot execute consumes nothing, so the motion stays available for the buffer.
	FGSTN_InputHistory Blocked = PlayTo(*this, TEXT("0:2t 4:8t"), *Settings);
	const FGSTN_SlotResolution Refused = ResolveSlots(Motions, Blocked, *Settings, [](int32) { return false; });
	TestEqual(TEXT("an unavailable command does not resolve"), Refused.SlotIndex, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and marks nothing"), Blocked.GetLastConsumedStickFrame(), static_cast<int32>(FGSTN_InputHistory::AncientFrame));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
