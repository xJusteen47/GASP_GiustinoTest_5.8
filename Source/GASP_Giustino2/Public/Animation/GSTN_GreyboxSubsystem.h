// Greybox capsule switch (greybox-capsula, owner 2026-11-24 2A): shows a capsule with a nose in place of the character mesh, to judge the
// movement feel without final animations.
//   gstn.Greybox 0 = the character as it is
//   gstn.Greybox 1 = every pawn's character mesh (the GASP driver mesh: an anim class of gstn.Loco.Base's set) is hidden but keeps animating,
//                    and a capsule mesh (/Game/GSTN/Greybox/SK_GSTN_GreyboxCapsule, anim Blueprint ABP_GSTN_GreyboxCapsule) attached to it
//                    copies its pose by bone names and adds squash, stretch and lean (UGSTN_GreyboxAnimInstance)
// The driver stays the invisible mannequin, so hitboxes, hurtboxes, sockets and the simulation do not change (skin decision 1A,
// 2026-11-23: one fixed invisible driver). Skin parts and weapons attached to the driver are hidden with it. Combine with gstn.Loco.Base 2
// for the simple chooser graph. Per process, like gstn.Loco.Base; presentation only. Default 1 since 2026-11-25 (owner: the capsule is the
// playtest look); harness runs pin 0 through Tools/CI/Run-Timed.ps1, so a capture shows the character unless its driver sets 1.
//
// Kit look on the capsule (owner 2026-11-24 14:43-14:45): the kit's stand-in (the coloured box of UGSTN_KitPlaceholderLookSubsystem, hidden
// with the driver) becomes a half-circle collar behind the capsule's upper back, in the same colour (ColourForKit, so it changes with the
// kit); a kit whose asset name contains one of gstn.Greybox.SwordKits (default "Overlord": owner 14:45, the Overlord kit only) also carries the greatsword on the
// back. Both are static meshes made by setup_greybox_assets.py (step accessories), modelled in the capsule's component space and riding
// its pelvis, so they tilt and squash with the rigid body.
//
// Sword in hand (owner 2026-11-30, Overlord F.S / F.S Aerial "animazioni per la capsula e lo spadone"): while the driver plays a montage whose
// name contains one of gstn.Greybox.SwordMoves (the Overlord's sword strikes), a second greatsword (SM_GSTN_Greybox_GreatswordHand, the same
// sword built along +Z around its grip) is held in the capsule's right hand (between both hands when they are together), whatever the kit, and the one on the back hides. The blade goes
// along the forearm (lowerarm_r -> hand_r, as the move's hitbox paths assume the sword continues the arm) and its edge leads the swing (the
// plane the forearm turns in). Presentation only: it reads the drawn pose, the simulation never reads it.
//
// Looks (#141 T2, owner 2026-12-06: switching between the original capsule, the "Rayman" and the real character must be one choice, no
// scattered logic): every pawn shows one look, EGSTN_GreyboxLook Real / Capsule / Rayman. A look is a mesh plus an anim class: the capsule
// is SK_GSTN_GreyboxCapsule + ABP_GSTN_GreyboxCapsule; the Rayman (a torso, a head with the nose, two floating hands and two floating feet,
// proportions of the remake's adult Link) is SK_GSTN_GreyboxRayman + ABP_GSTN_GreyboxRayman, a child of the capsule's anim Blueprint with its
// own shape settings and move clips. Both copy the hidden driver's pose the same way; nothing below them changes with the look.
// Which look: gstn.Greybox.Force (tests) > a UGSTN_GreyboxLookComponent on the pawn (Blueprint or instance) > gstn.Greybox (the default).
// This subsystem is the only place that applies it.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "GSTN_GreyboxSubsystem.generated.h"

/** What a pawn shows in place of its character mesh (the values of gstn.Greybox) */
UENUM(BlueprintType)
enum class EGSTN_GreyboxLook : uint8
{
	/** The character mesh as it is */
	Real = 0,
	/** The original capsule with a nose and hand / foot markers */
	Capsule = 1,
	/** Torso, head with the nose, floating hands and feet (#141 T2) */
	Rayman = 2,
};

/**
 * Per-pawn choice of the greybox look (#141 T2): put it on a character Blueprint for its default, or on one placed instance to differ from
 * the rest. Without it the pawn follows gstn.Greybox; gstn.Greybox.Force overrides every pawn (tests). Presentation only
 */
UCLASS(ClassGroup = (GSTN), meta = (BlueprintSpawnableComponent))
class GASP_GIUSTINO2_API UGSTN_GreyboxLookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSTN_GreyboxLookComponent() { PrimaryComponentTick.bCanEverTick = false; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Greybox")
	EGSTN_GreyboxLook Look = EGSTN_GreyboxLook::Capsule;
};

class USceneComponent;
class USkeletalMeshComponent;

UCLASS()
class GASP_GIUSTINO2_API UGSTN_GreyboxSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* CapsuleMeshPath = TEXT("/Game/GSTN/Greybox/SK_GSTN_GreyboxCapsule.SK_GSTN_GreyboxCapsule");
	static constexpr const TCHAR* CapsuleAnimClassPath = TEXT("/Game/GSTN/Greybox/ABP_GSTN_GreyboxCapsule.ABP_GSTN_GreyboxCapsule_C");
	static constexpr const TCHAR* RaymanMeshPath = TEXT("/Game/GSTN/Greybox/SK_GSTN_GreyboxRayman.SK_GSTN_GreyboxRayman");
	static constexpr const TCHAR* RaymanAnimClassPath = TEXT("/Game/GSTN/Greybox/ABP_GSTN_GreyboxRayman.ABP_GSTN_GreyboxRayman_C");
	static constexpr const TCHAR* CollarMeshPath = TEXT("/Game/GSTN/Greybox/SM_GSTN_Greybox_Collar.SM_GSTN_Greybox_Collar");
	static constexpr const TCHAR* SwordMeshPath = TEXT("/Game/GSTN/Greybox/SM_GSTN_Greybox_Greatsword.SM_GSTN_Greybox_Greatsword");
	static constexpr const TCHAR* HandSwordMeshPath = TEXT("/Game/GSTN/Greybox/SM_GSTN_Greybox_GreatswordHand.SM_GSTN_Greybox_GreatswordHand");
	/** Where the hand closes on the hand sword, cm along its blade axis from the pommel (setup_greybox_assets.py: grip from 1 to 23) */
	static constexpr float HandSwordGripCm = 12.f;

	/** Pure: does a kit whose asset name is KitName carry the greatsword, for a comma-separated list of name parts (case-insensitive) */
	static bool KitCarriesSword(const FString& KitName, const FString& SwordKits);

	/** Pure: does Name contain one of the comma-separated Parts (case-insensitive, blanks ignored). KitCarriesSword and the sword moves use it */
	static bool NameHasPart(const FString& Name, const FString& Parts);

	/**
	 * Pure: the hand sword's rotation (local +Z = blade, local X = the blade's width, so the edge) for a blade along BladeDir that turns about
	 * SwingNormal. The width lies in the swing plane, so the edge leads the cut; a normal along the blade falls back to FallbackNormal
	 */
	static FQuat HandSwordRotation(const FVector& BladeDir, const FVector& SwingNormal, const FVector& FallbackNormal);

	/**
	 * Pure: the look of one pawn. Force (gstn.Greybox.Force) wins when it is a look (0-2), then the pawn's own choice, then Global
	 * (gstn.Greybox). Values out of range are the capsule, like any non-zero gstn.Greybox was before the looks
	 */
	static EGSTN_GreyboxLook ResolveLook(int32 Global, int32 Force, bool bPawnHasLook, EGSTN_GreyboxLook PawnLook);

	/** Pure: a cvar value as a look (0 Real, 1 Capsule, 2 Rayman; anything else non-zero = Capsule) */
	static EGSTN_GreyboxLook LookFromValue(int32 Value);

	/** True when gstn.Greybox (or its force) asks for a greybox look by default; a pawn may still choose its own */
	static bool IsEnabled();

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	/** What one driver mesh looked like before the capsule took its place */
	struct FDriverState
	{
		TWeakObjectPtr<USkeletalMeshComponent> Capsule;
		uint8 TickOption = 0;
		/** Attached visuals (skin parts, weapons) hidden with the driver, and whether each was hidden before */
		TArray<TPair<TWeakObjectPtr<USceneComponent>, bool>> HiddenChildren;
		bool bDriverWasHidden = false;
		/** Kit look on the capsule (null when the mesh assets are missing) and the kit it shows */
		TWeakObjectPtr<class UStaticMeshComponent> Collar;
		TWeakObjectPtr<class UStaticMeshComponent> Sword;
		/** The greatsword held during a sword move, its blade direction last frame and the plane it last turned in (presentation state) */
		TWeakObjectPtr<class UStaticMeshComponent> HandSword;
		FVector LastBladeDir = FVector::ZeroVector;
		FVector SwingNormal = FVector::ZeroVector;
		bool bWielding = false;
		FPrimaryAssetId ShownKit;
		bool bKitShown = false;
		/** The readability component (hitbox blade, swing trail, hit flash; #141) this greybox added to the pawn; null if the pawn had its own */
		TWeakObjectPtr<class UGSTN_MoveReadabilityComponent> Readability;
		/** The look shown (never Real: a pawn back to Real has no state) */
		EGSTN_GreyboxLook Look = EGSTN_GreyboxLook::Capsule;
	};

	/** Pure: should the greybox hide this child of the hidden driver? Effects (UFXSystemComponent: Niagara, Cascade) stay: a move's trail on the fist must show */
	static bool ShouldHideDriverChild(const USceneComponent* Child);

	/** Collar colour and sword visibility for the owner's applied kit (cheap: only acts when the kit changes) */
	void UpdateKitLook(USkeletalMeshComponent& Driver, FDriverState& State);
	/** Shows the hand sword during a sword move (gstn.Greybox.SwordMoves) and places it on the capsule's forearm; hides it after */
	void UpdateHandSword(USkeletalMeshComponent& Driver, FDriverState& State);
	class UStaticMeshComponent* AddAccessory(USkeletalMeshComponent& Capsule, class UStaticMesh* Mesh, FName Name);

	void HandleActorSpawned(AActor* Actor);
	bool IsDriverMesh(const USkeletalMeshComponent* Mesh) const;
	EGSTN_GreyboxLook LookFor(const USkeletalMeshComponent& Driver) const;
	void Enable(USkeletalMeshComponent* Driver, EGSTN_GreyboxLook Look);
	void Disable(USkeletalMeshComponent* Driver, FDriverState& State);
	bool LoadAssets(EGSTN_GreyboxLook Look);

	FDelegateHandle SpawnHandle;
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> Meshes;
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, FDriverState> Drivers;

	TWeakObjectPtr<class USkeletalMesh> CapsuleMesh;
	TWeakObjectPtr<UClass> CapsuleAnimClass;
	TWeakObjectPtr<class USkeletalMesh> RaymanMesh;
	TWeakObjectPtr<UClass> RaymanAnimClass;
	bool bRaymanLoadFailed = false;
	TWeakObjectPtr<class UStaticMesh> CollarMesh;
	TWeakObjectPtr<class UStaticMesh> SwordMesh;
	TWeakObjectPtr<class UStaticMesh> HandSwordMesh;
	bool bLoadFailed = false;
};
