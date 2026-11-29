// Combat simulation (GAS-NPP fork).

#pragma once

#include "CoreMinimal.h"
#include "Grants/GSTN_GrantSlots.h"
#include "Simulation/GSTN_CombatTickExtension.h"

class AActor;
class UAbilitySystemComponent;

/**
 * Runs the grant sets (docs/notes/plans/grant-set.md) at BeforeTagProjection, after every source wrote its slot this frame (priority 1000: the
 * held, link and backpack extensions run before it):
 *  1. the sets that are on in In and in Out (the active weapon from ActiveWeaponIndex, then the stored slots, FGSTN_GrantSlots::GatherActive);
 *  2. the effects of the sets that went off are removed, then the effects of the sets that came on are applied, by class, each apply removing
 *     its class first (FGSTN_LinkEffects' rule: a re-simulated frame computes the same operations, and an effect that survived a rollback is
 *     not stacked);
 *  3. every set of the loadout gets its ActiveTag (and GrantedTags) set to 1 or 0 on the ability system: set, never added, so a re-simulated
 *     frame inherits nothing. The bindings of a set require that tag, its abilities refuse to start without it (UGSTN_GA_Base).
 *
 * The sets themselves are content resolved where the loadout was compiled (FGSTN_GrantAttach); the tick reads only the sync state and that
 * resolved data. Deterministic, no net mode branch, no state outside the fragment.
 *
 * A GrantedTag must be a tag nothing else projects: the count is set from the sets alone.
 */
class GSTNCOMBATNP_API FGSTN_GrantTickExtension : public IGSTN_CombatTickExtension
{
public:
	static constexpr int32 ExtensionPriority = 1000;

	virtual uint8 GetTypeId() const override { return GSTNFeatureIds::Grant; }
	virtual int32 GetPriority() const override { return ExtensionPriority; }
	virtual void OnCombatHook(EGSTN_CombatHookPoint Point, FGSTN_CombatTickContext& Context) override;

	/** Steps 2 and 3 on one entity, from the two active lists (tests call it with lists they build) */
	static void Step(const AActor* Owner, UAbilitySystemComponent& AbilitySystem, const FGSTN_ActiveGrantList& In, const FGSTN_ActiveGrantList& Out);
};
