#include "Tests/GSTN_CombatTestUtils.h"
#include "Grants/GSTN_GrantSlots.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantSlotsSetClearTest, "GSTNCombat.Core.Grant.SetClear", GSTN_CORE_TEST_FLAGS)
bool FGSTN_GrantSlotsSetClearTest::RunTest(const FString& Parameters)
{
	FGSTN_GrantFragmentRegistration::Register();
	FGSTN_SyncFragmentArray Fragments;

	TestFalse(TEXT("the weapon is never stored"), FGSTN_GrantSlots::Set(Fragments, GSTNGrantSources::Weapon, 3, 1));
	TestTrue(TEXT("nothing stored, no fragment"), Fragments.IsEmpty());

	TestTrue(TEXT("held set"), FGSTN_GrantSlots::Set(Fragments, GSTNGrantSources::Held, 5, 1));
	TestTrue(TEXT("pickup set"), FGSTN_GrantSlots::Set(Fragments, GSTNGrantSources::Pickup, 2, 7));
	const FGSTN_GrantSlot* Held = FGSTN_GrantSlots::Find(Fragments, GSTNGrantSources::Held);
	TestTrue(TEXT("held found"), Held && Held->SetIndex == 5 && Held->Serial == 1);

	// The same source overwrites its own slot, it never takes a second one
	TestTrue(TEXT("held again"), FGSTN_GrantSlots::Set(Fragments, GSTNGrantSources::Held, 6, 2));
	const FGSTN_GrantFragment* Fragment = FGSTN_SyncFragmentList::Find<FGSTN_GrantFragment>(Fragments);
	int32 Used = 0;
	for (const FGSTN_GrantSlot& Slot : Fragment->Slots)
	{
		Used += Slot.IsEmpty() ? 0 : 1;
	}
	TestEqual(TEXT("two slots used"), Used, 2);

	// Set index 0 clears; the last clear removes the fragment
	FGSTN_GrantSlots::Set(Fragments, GSTNGrantSources::Held, 0, 3);
	TestNull(TEXT("held cleared"), FGSTN_GrantSlots::Find(Fragments, GSTNGrantSources::Held));
	FGSTN_GrantSlots::Clear(Fragments, GSTNGrantSources::Pickup);
	TestTrue(TEXT("empty fragment removed"), Fragments.IsEmpty());

	// Four sources fill the slots; a fifth is refused, nothing overwritten
	TestTrue(TEXT("s2"), FGSTN_GrantSlots::Set(Fragments, 2, 1, 0));
	TestTrue(TEXT("s3"), FGSTN_GrantSlots::Set(Fragments, 3, 1, 0));
	TestTrue(TEXT("s4"), FGSTN_GrantSlots::Set(Fragments, 4, 1, 0));
	TestTrue(TEXT("s128"), FGSTN_GrantSlots::Set(Fragments, 128, 1, 0));
	TestFalse(TEXT("fifth refused"), FGSTN_GrantSlots::Set(Fragments, 129, 1, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantSlotsOrderDiffTest, "GSTNCombat.Core.Grant.OrderAndDiff", GSTN_CORE_TEST_FLAGS)
bool FGSTN_GrantSlotsOrderDiffTest::RunTest(const FString& Parameters)
{
	// Slots filled in another order give the same active list: the rank is the source, not the slot
	FGSTN_GrantFragment A;
	A.Slots[0] = { 9, 1, GSTNGrantSources::Zone };
	A.Slots[1] = { 4, 2, GSTNGrantSources::Held };
	FGSTN_GrantFragment B;
	B.Slots[2] = { 4, 2, GSTNGrantSources::Held };
	B.Slots[3] = { 9, 1, GSTNGrantSources::Zone };
	FGSTN_ActiveGrantList ListA;
	FGSTN_ActiveGrantList ListB;
	FGSTN_GrantSlots::GatherActive(&A, 1, ListA);
	FGSTN_GrantSlots::GatherActive(&B, 1, ListB);
	TestTrue(TEXT("same list"), ListA == ListB);
	if (TestEqual(TEXT("weapon and two slots"), ListA.Num(), 3))
	{
		TestEqual(TEXT("weapon first"), static_cast<int32>(ListA[0].Source), static_cast<int32>(GSTNGrantSources::Weapon));
		TestEqual(TEXT("then held"), static_cast<int32>(ListA[1].Source), static_cast<int32>(GSTNGrantSources::Held));
		TestEqual(TEXT("then zone"), static_cast<int32>(ListA[2].Source), static_cast<int32>(GSTNGrantSources::Zone));
	}

	// Weapon switch 1 -> 0, held taken again (new serial), zone unchanged
	FGSTN_GrantFragment C = A;
	C.Slots[1].Serial = 3;
	FGSTN_ActiveGrantList ListC;
	FGSTN_GrantSlots::GatherActive(&C, 0, ListC);
	FGSTN_ActiveGrantList Removed;
	FGSTN_ActiveGrantList Added;
	FGSTN_GrantSlots::Diff(ListA, ListC, Removed, Added);
	TestEqual(TEXT("two removed"), Removed.Num(), 2);
	TestEqual(TEXT("two added"), Added.Num(), 2);
	TestTrue(TEXT("zone untouched"), !Removed.ContainsByPredicate([](const FGSTN_ActiveGrant& G) { return G.Source == GSTNGrantSources::Zone; }));

	// Same frame twice (a re-simulation): nothing to do
	FGSTN_GrantSlots::Diff(ListC, ListC, Removed, Added);
	TestTrue(TEXT("idempotent"), Removed.IsEmpty() && Added.IsEmpty());

	// No weapon (INDEX_NONE) and no fragment: empty
	FGSTN_ActiveGrantList None;
	FGSTN_GrantSlots::GatherActive(nullptr, INDEX_NONE, None);
	TestTrue(TEXT("nothing on"), None.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTN_GrantFragmentSerializeTest, "GSTNCombat.Core.Grant.Serialize", GSTN_CORE_TEST_FLAGS)
bool FGSTN_GrantFragmentSerializeTest::RunTest(const FString& Parameters)
{
	FGSTN_GrantFragment Original;
	Original.Slots[1] = { 300, 17, GSTNGrantSources::Held };
	Original.Slots[3] = { 2, 255, GSTNGrantSources::FirstGame };

	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	Original.NetSerialize(Writer);

	FGSTN_GrantFragment Read;
	Read.Slots[0] = { 1, 1, GSTNGrantSources::Zone };
	FMemoryReader Reader(Bytes);
	Read.NetSerialize(Reader);
	TestTrue(TEXT("round trip, stale slot cleared"), Read == Original);
	TestFalse(TEXT("no reconcile when equal"), Read.ShouldReconcile(Original));
	Read.Slots[1].Serial = 18;
	TestTrue(TEXT("reconcile on a serial"), Read.ShouldReconcile(Original));

	TArray<uint8> EmptyBytes;
	FMemoryWriter EmptyWriter(EmptyBytes);
	FGSTN_GrantFragment Empty;
	Empty.NetSerialize(EmptyWriter);
	TestTrue(TEXT("empty fragment is one byte"), EmptyBytes.Num() <= 1);
	return true;
}

#endif
