// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).

#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "GSTN_VolumeValidator.generated.h"

class UActorComponent;
class UBlueprint;
class UGSTN_HurtboxSetDefinition;

/** What the hurtbox/capsule check found (UX-4), as text for the Data Validation context or a test */
struct FGSTN_VolumeFindings
{
	TArray<FText> Errors;
	TArray<FText> Warnings;
};

/**
 * UX-4 Data Validation of a combatant's volumes: a Blueprint with a combat component (UGSTN_CombatSimComponent, BP_* pawns and enemies) must
 * name a hurtbox set (warning: without one the entity cannot be hit), the set must have hurtboxes (error), and the shapes must fit the scale
 * of the pawn's capsule (warning: a set authored for a much bigger or smaller character), and every part of a part set the Blueprint names
 * (GSTNParts' attach component, DefaultPartSet) must name hurtboxes the set has (error). The parts are read by reflection (a "Parts" array of
 * structs with a "Hurtboxes" array of names) so this module never depends on the optional GSTNParts plugin.
 */
UCLASS()
class UGSTN_CombatVolumeValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

public:
	/**
	 * The checks on a set against a capsule (HalfHeight / Radius of the pawn's capsule, 0 when unknown: no scale check). Shapes that follow a bone
	 * are left out of the distance check (their place comes from the animation). Pure, for the tests
	 */
	static FGSTN_VolumeFindings CheckHurtboxes(const UGSTN_HurtboxSetDefinition* Set, float CapsuleHalfHeight, float CapsuleRadius);

	/** Every hurtbox name the parts of PartSet name (reflection: Parts[].Hurtboxes) that Set does not have, as "part: hurtbox". Pure, for the tests */
	static TArray<FString> FindMissingPartHurtboxes(const UObject* PartSet, const UGSTN_HurtboxSetDefinition* Set);

	/** The first template of Class in the Blueprint: native components of its default object, then the construction scripts up the hierarchy */
	static UActorComponent* FindComponentTemplate(const UBlueprint& Blueprint, const UClass* Class);

protected:
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& InContext) override;
};
