#include "Animation/GSTN_GreyboxSubsystem.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/GSTN_LocoBaseSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "Loadout/GSTN_LoadoutComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FXSystemComponent.h"
#include "Pickups/GSTN_KitPlaceholderLook.h"
#include "Presentation/GSTN_MoveReadabilityComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNGreybox, Log, All);

namespace GSTNGreybox
{
	static TAutoConsoleVariable<int32> CVarGreybox(
		// Default 1 since 2026-11-25 (owner: the capsule is the playtest look, no more typing it every Play). The harness pins 0 for its runs
		// (Tools/CI/Run-Timed.ps1, -ini [ConsoleVariables]) so captures and baselines keep the character mesh unless a driver sets 1 itself.
		TEXT("gstn.Greybox"), 1,
		TEXT("Greybox look in place of the character mesh (judge the movement feel without final animations). 0 = the real character, 1 = capsule ")
		TEXT("with a nose that copies the hidden driver's pose and squashes / leans (default), 2 = Rayman (torso, head with the nose, floating ")
		TEXT("hands and feet; #141). A pawn with a GSTN Greybox Look component uses its own. Hitboxes unchanged. Pair with gstn.Loco.Base 2."),
		ECVF_Default);

	static TAutoConsoleVariable<int32> CVarGreyboxForce(
		TEXT("gstn.Greybox.Force"), -1,
		TEXT("Tests: 0, 1 or 2 forces that look on every pawn, over their GSTN Greybox Look components; -1 = off (each pawn's own, else gstn.Greybox)."),
		ECVF_Default);

	static TAutoConsoleVariable<FString> CVarSwordKits(
		TEXT("gstn.Greybox.SwordKits"), TEXT("Overlord"),
		TEXT("Kits whose asset name contains one of these comma-separated parts carry the greatsword on the greybox capsule's back."),
		ECVF_Default);

	static TAutoConsoleVariable<FString> CVarSwordMoves(
		TEXT("gstn.Greybox.SwordMoves"), TEXT("OverlordRef_FS,OverlordRef_NS"),
		TEXT("While the character plays a montage whose name contains one of these comma-separated parts, the greybox capsule holds the ")
		TEXT("greatsword in its right hand (any kit) instead of on its back. Empty = never. Default: the Overlord's sword strikes (F.S, F.S Aerial, N.S, N.S Aerial)."),
		ECVF_Default);

	static TAutoConsoleVariable<FString> CVarSwordCentredMoves(
		TEXT("gstn.Greybox.SwordCentredMoves"), TEXT("OverlordRef_FS"),
		TEXT("Sword moves whose cut is a vertical arc on the body's axis (their hitboxes are centred on the facing, owner 2026-11-25): the hand ")
		TEXT("sword is drawn in that plane, so it passes through the hitboxes instead of a shoulder's width to the side. Default: F.S and F.S Aerial."),
		ECVF_Default);

	static const FName CapsuleComponentName(TEXT("GSTN_GreyboxCapsule"));
	static const FName HandBone(TEXT("hand_r"));
	static const FName ForearmBone(TEXT("lowerarm_r"));
	static const FName OffHandBone(TEXT("hand_l"));
	static const FName OffForearmBone(TEXT("lowerarm_l"));
	/** Hands closer than this hold the sword together: the grip goes between them (a two-handed overhead cut stays on the body's axis) */
	static constexpr double TwoHandGripCm = 30.0;
	/** Below this turn of the blade per frame (radians) the swing plane is not measured again: a held pose keeps the last plane */
	static constexpr double MinSwingRadians = 0.01;
	static const FName PelvisBone(TEXT("pelvis"));
}

EGSTN_GreyboxLook UGSTN_GreyboxSubsystem::LookFromValue(int32 Value)
{
	switch (Value)
	{
	case 0:
		return EGSTN_GreyboxLook::Real;
	case 2:
		return EGSTN_GreyboxLook::Rayman;
	default:
		return EGSTN_GreyboxLook::Capsule;
	}
}

EGSTN_GreyboxLook UGSTN_GreyboxSubsystem::ResolveLook(int32 Global, int32 Force, bool bPawnHasLook, EGSTN_GreyboxLook PawnLook)
{
	if (Force >= 0 && Force <= 2)
	{
		return LookFromValue(Force);
	}
	return bPawnHasLook ? PawnLook : LookFromValue(Global);
}

bool UGSTN_GreyboxSubsystem::IsEnabled()
{
	return ResolveLook(GSTNGreybox::CVarGreybox.GetValueOnGameThread(), GSTNGreybox::CVarGreyboxForce.GetValueOnGameThread(), false,
		EGSTN_GreyboxLook::Real) != EGSTN_GreyboxLook::Real;
}

EGSTN_GreyboxLook UGSTN_GreyboxSubsystem::LookFor(const USkeletalMeshComponent& Driver) const
{
	const AActor* Owner = Driver.GetOwner();
	const UGSTN_GreyboxLookComponent* Own = Owner ? Owner->FindComponentByClass<UGSTN_GreyboxLookComponent>() : nullptr;
	return ResolveLook(GSTNGreybox::CVarGreybox.GetValueOnGameThread(), GSTNGreybox::CVarGreyboxForce.GetValueOnGameThread(), Own != nullptr,
		Own ? Own->Look : EGSTN_GreyboxLook::Real);
}

bool UGSTN_GreyboxSubsystem::NameHasPart(const FString& Name, const FString& Parts)
{
	TArray<FString> Split;
	Parts.ParseIntoArray(Split, TEXT(","), true);
	for (FString& Part : Split)
	{
		Part.TrimStartAndEndInline();
		if (!Part.IsEmpty() && Name.Contains(Part, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool UGSTN_GreyboxSubsystem::ShouldHideDriverChild(const USceneComponent* Child)
{
	// 2026-12-05 (#141): every primitive on the driver was hidden, effects included, so a move's cosmetic window trail spawned on the hidden
	// mannequin's fist never showed in greybox. Effects stay visible; meshes (skin parts, weapons) are still hidden
	return Cast<UPrimitiveComponent>(Child) && !Cast<UFXSystemComponent>(Child);
}

bool UGSTN_GreyboxSubsystem::KitCarriesSword(const FString& KitName, const FString& SwordKits)
{
	return NameHasPart(KitName, SwordKits);
}

FQuat UGSTN_GreyboxSubsystem::HandSwordRotation(const FVector& BladeDir, const FVector& SwingNormal, const FVector& FallbackNormal)
{
	const FVector Z = BladeDir.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	// The cut moves along Normal x Blade: the blade's width (local X) goes there, so its edge leads
	FVector X = FVector::CrossProduct(SwingNormal, Z);
	if (X.SizeSquared() < UE_KINDA_SMALL_NUMBER)
	{
		X = FVector::CrossProduct(FallbackNormal, Z);
	}
	if (X.SizeSquared() < UE_KINDA_SMALL_NUMBER)
	{
		X = FVector::CrossProduct(FVector::UpVector, Z);
	}
	return FRotationMatrix::MakeFromZX(Z, X).ToQuat();
}

bool UGSTN_GreyboxSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void UGSTN_GreyboxSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UGSTN_GreyboxSubsystem::HandleActorSpawned));
	for (TActorIterator<APawn> It(&InWorld); It; ++It)
	{
		HandleActorSpawned(*It);
	}
}

void UGSTN_GreyboxSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::Deinitialize();
}

void UGSTN_GreyboxSubsystem::HandleActorSpawned(AActor* Actor)
{
	if (!Cast<APawn>(Actor))
	{
		return;
	}
	TInlineComponentArray<USkeletalMeshComponent*> ActorMeshes(Actor);
	for (USkeletalMeshComponent* Mesh : ActorMeshes)
	{
		if (Mesh->GetFName() != GSTNGreybox::CapsuleComponentName)
		{
			Meshes.AddUnique(Mesh);
		}
	}
}

bool UGSTN_GreyboxSubsystem::IsDriverMesh(const USkeletalMeshComponent* Mesh) const
{
	// The GASP character mesh runs one of the locomotion bases; ragdolls, NPC props and skin parts (leader pose followers) do not
	const UClass* AnimClass = Mesh->AnimClass.Get(); // GetAnimClass() is non-const in 5.9; the property is public
	if (!AnimClass)
	{
		return false;
	}
	if (UGSTN_LocoBaseSubsystem::IsCurrentBaseClass(AnimClass))
	{
		return true;
	}
	const FString Path = AnimClass->GetPathName();
	return Path == UGSTN_LocoBaseSubsystem::StockBaseClassPath || Path == UGSTN_LocoBaseSubsystem::SimpleBaseClassPath;
}

bool UGSTN_GreyboxSubsystem::LoadAssets(EGSTN_GreyboxLook Look)
{
	if (Look == EGSTN_GreyboxLook::Rayman && (!RaymanMesh.IsValid() || !RaymanAnimClass.IsValid()) && !bRaymanLoadFailed)
	{
		RaymanMesh = LoadObject<USkeletalMesh>(nullptr, RaymanMeshPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		RaymanAnimClass = LoadClass<UAnimInstance>(nullptr, RaymanAnimClassPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		bRaymanLoadFailed = !RaymanMesh.IsValid() || !RaymanAnimClass.IsValid();
		if (bRaymanLoadFailed)
		{
			UE_LOG(LogGSTNGreybox, Warning, TEXT("gstn.Greybox 2: cannot load %s or %s (run Tools/GAS/greybox/setup_greybox_assets.py, steps rayman,rayman_abp): ")
				TEXT("the Rayman pawns show the capsule"), RaymanMeshPath, RaymanAnimClassPath);
		}
	}
	if ((!CapsuleMesh.IsValid() || !CapsuleAnimClass.IsValid()) && !bLoadFailed)
	{
		CapsuleMesh = LoadObject<USkeletalMesh>(nullptr, CapsuleMeshPath);
		CapsuleAnimClass = LoadClass<UAnimInstance>(nullptr, CapsuleAnimClassPath);
		bLoadFailed = !CapsuleMesh.IsValid() || !CapsuleAnimClass.IsValid();
		// Optional: without them the capsule simply shows no kit look (older asset sets)
		CollarMesh = LoadObject<UStaticMesh>(nullptr, CollarMeshPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		SwordMesh = LoadObject<UStaticMesh>(nullptr, SwordMeshPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		HandSwordMesh = LoadObject<UStaticMesh>(nullptr, HandSwordMeshPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (bLoadFailed)
		{
			UE_LOG(LogGSTNGreybox, Warning, TEXT("gstn.Greybox: cannot load %s or %s (run Tools/GAS/greybox/setup_greybox_assets.py)"),
				CapsuleMeshPath, CapsuleAnimClassPath);
		}
	}
	return !bLoadFailed;
}

void UGSTN_GreyboxSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (int32 Index = Meshes.Num() - 1; Index >= 0; --Index)
	{
		USkeletalMeshComponent* Mesh = Meshes[Index].Get();
		if (!Mesh)
		{
			Drivers.Remove(Meshes[Index]);
			Meshes.RemoveAtSwap(Index);
			continue;
		}
		const EGSTN_GreyboxLook Look = LookFor(*Mesh);
		FDriverState* State = Drivers.Find(Mesh);
		// Another look (a cvar, a component changed at run time): back to the driver first, the new look is put on below
		if (State && State->Look != Look)
		{
			Disable(Mesh, *State);
			Drivers.Remove(Mesh);
			State = nullptr;
		}
		if (Look != EGSTN_GreyboxLook::Real && !State && IsDriverMesh(Mesh))
		{
			Enable(Mesh, Look);
		}
		else if (State)
		{
			UpdateKitLook(*Mesh, *State);
			UpdateHandSword(*Mesh, *State);
			// Something else (a skin swap, a loadout) may show the driver or attach new visuals again: keep them hidden
			if (Mesh->bHiddenInGame == false)
			{
				Mesh->SetHiddenInGame(true, false);
			}
			for (USceneComponent* Child : Mesh->GetAttachChildren())
			{
				if (Child && Child != State->Capsule.Get() && ShouldHideDriverChild(Child) && !Child->bHiddenInGame)
				{
					State->HiddenChildren.Emplace(Child, false);
					Child->SetHiddenInGame(true, true);
				}
			}
		}
	}
}

void UGSTN_GreyboxSubsystem::Enable(USkeletalMeshComponent* Driver, EGSTN_GreyboxLook Look)
{
	if (!LoadAssets(Look))
	{
		return;
	}
	// A Rayman without its assets falls back to the capsule's mesh and anim class, but keeps its look (no re-enable every frame)
	const bool bRayman = Look == EGSTN_GreyboxLook::Rayman && !bRaymanLoadFailed;
	AActor* Owner = Driver->GetOwner();
	USkeletalMeshComponent* Capsule = NewObject<USkeletalMeshComponent>(Owner, GSTNGreybox::CapsuleComponentName, RF_Transient);
	Capsule->SetSkeletalMesh(bRayman ? RaymanMesh.Get() : CapsuleMesh.Get());
	Capsule->SetAnimInstanceClass(bRayman ? RaymanAnimClass.Get() : CapsuleAnimClass.Get());
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Capsule->SetGenerateOverlapEvents(false);
	Capsule->SetupAttachment(Driver);
	Capsule->RegisterComponent();
	// Tick after the driver so Copy Pose From Mesh reads this frame's pose
	Capsule->AddTickPrerequisiteComponent(Driver);

	FDriverState State;
	State.Capsule = Capsule;
	State.Look = Look;
	// The collar and the sword on the back are modelled on the capsule's upper back: the Rayman's torso is smaller, it carries neither
	// (the hand sword of the sword moves follows the hands, so both looks hold it)
	State.Collar = bRayman ? nullptr : AddAccessory(*Capsule, CollarMesh.Get(), TEXT("GSTN_GreyboxCollar"));
	State.Sword = bRayman ? nullptr : AddAccessory(*Capsule, SwordMesh.Get(), TEXT("GSTN_GreyboxSword"));
	State.TickOption = static_cast<uint8>(Driver->VisibilityBasedAnimTickOption);
	State.bDriverWasHidden = Driver->bHiddenInGame;
	for (USceneComponent* Child : Driver->GetAttachChildren())
	{
		if (Child && Child != Capsule && ShouldHideDriverChild(Child))
		{
			State.HiddenChildren.Emplace(Child, Child->bHiddenInGame != 0); // bitfield: no reference binds to it
			Child->SetHiddenInGame(true, true);
		}
	}
	// Skin parts that follow the driver through leader pose may hang anywhere on the actor: hide them too
	TInlineComponentArray<USkinnedMeshComponent*> Skinned(Owner);
	for (USkinnedMeshComponent* Part : Skinned)
	{
		if (Part && Part != Capsule && Part != Driver && Part->LeaderPoseComponent.Get() == Driver && !State.HiddenChildren.ContainsByPredicate(
			[Part](const TPair<TWeakObjectPtr<USceneComponent>, bool>& Entry) { return Entry.Key.Get() == Part; }))
		{
			State.HiddenChildren.Emplace(Part, Part->bHiddenInGame != 0);
			Part->SetHiddenInGame(true, false);
		}
	}
	// Readability (#141, owner 1A 3A): the hitbox blade, the swing trail and the hit flash on every greybox pawn. A pawn that has its own
	// (a Blueprint child placed by hand) keeps it and the greybox leaves it alone
	if (!Owner->FindComponentByClass<UGSTN_MoveReadabilityComponent>())
	{
		UGSTN_MoveReadabilityComponent* Readability = NewObject<UGSTN_MoveReadabilityComponent>(Owner,
			MakeUniqueObjectName(Owner, UGSTN_MoveReadabilityComponent::StaticClass(), TEXT("GSTN_GreyboxReadability")), RF_Transient);
		Readability->RegisterComponent();
		State.Readability = Readability;
	}
	// Hidden but still animating and refreshing bones: the capsule copies them, the hitboxes read them
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Driver->SetHiddenInGame(true, false);
	Drivers.Add(Driver, MoveTemp(State));
	UE_LOG(LogGSTNGreybox, Log, TEXT("gstn.Greybox: %s on %s"), bRayman ? TEXT("Rayman") : TEXT("capsule"), *GetNameSafe(Owner));
}

void UGSTN_GreyboxSubsystem::Disable(USkeletalMeshComponent* Driver, FDriverState& State)
{
	for (UStaticMeshComponent* Accessory : {State.Collar.Get(), State.Sword.Get(), State.HandSword.Get()})
	{
		if (Accessory)
		{
			Accessory->DestroyComponent();
		}
	}
	if (USkeletalMeshComponent* Capsule = State.Capsule.Get())
	{
		Capsule->DestroyComponent();
	}
	if (UGSTN_MoveReadabilityComponent* Readability = State.Readability.Get())
	{
		Readability->DestroyComponent();
	}
	for (const TPair<TWeakObjectPtr<USceneComponent>, bool>& Child : State.HiddenChildren)
	{
		if (USceneComponent* Component = Child.Key.Get())
		{
			Component->SetHiddenInGame(Child.Value, true);
		}
	}
	Driver->VisibilityBasedAnimTickOption = static_cast<EVisibilityBasedAnimTickOption>(State.TickOption);
	Driver->SetHiddenInGame(State.bDriverWasHidden, false);
	UE_LOG(LogGSTNGreybox, Log, TEXT("gstn.Greybox: %s restored"), *GetNameSafe(Driver->GetOwner()));
}

UStaticMeshComponent* UGSTN_GreyboxSubsystem::AddAccessory(USkeletalMeshComponent& Capsule, UStaticMesh* Mesh, FName Name)
{
	const USkeletalMesh* CapsuleAsset = Capsule.GetSkeletalMeshAsset();
	const int32 Pelvis = CapsuleAsset ? CapsuleAsset->GetRefSkeleton().FindBoneIndex(GSTNGreybox::PelvisBone) : INDEX_NONE;
	if (!Mesh || Pelvis == INDEX_NONE)
	{
		return nullptr;
	}
	UStaticMeshComponent* Accessory = NewObject<UStaticMeshComponent>(Capsule.GetOwner(), Name, RF_Transient);
	Accessory->SetStaticMesh(Mesh);
	Accessory->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Accessory->SetGenerateOverlapEvents(false);
	Accessory->SetHiddenInGame(true);
	// Stored in the pelvis's local space (setup_greybox_assets.py), so no offset: the pelvis squash scales them along the same axes as
	// the body (an offset with a rotation would take the scale on the wrong axes and float them off the body; desktop run 4)
	Accessory->SetupAttachment(&Capsule, GSTNGreybox::PelvisBone);
	Accessory->RegisterComponent();
	return Accessory;
}

void UGSTN_GreyboxSubsystem::UpdateKitLook(USkeletalMeshComponent& Driver, FDriverState& State)
{
	const APawn* Pawn = Cast<APawn>(Driver.GetOwner());
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;
	const UGSTN_LoadoutComponent* Loadout = PlayerState ? PlayerState->FindComponentByClass<UGSTN_LoadoutComponent>() : nullptr;
	if (!Loadout && Pawn)
	{
		Loadout = Pawn->FindComponentByClass<UGSTN_LoadoutComponent>();
	}
	const FPrimaryAssetId Kit = Loadout && Loadout->HasLoadout() ? Loadout->GetApplied().PrimaryKit : FPrimaryAssetId();
	const bool bHasKit = Kit.IsValid();
	if (State.ShownKit == Kit && State.bKitShown == bHasKit)
	{
		return;
	}
	State.ShownKit = Kit;
	State.bKitShown = bHasKit;
	if (UStaticMeshComponent* Collar = State.Collar.Get())
	{
		Collar->SetHiddenInGame(!bHasKit);
		if (bHasKit)
		{
			// Same colour as the kit's box on the ground and on a back: the collar is that box's greybox look
			if (UMaterialInstanceDynamic* Material = Collar->CreateAndSetMaterialInstanceDynamic(0))
			{
				Material->SetVectorParameterValue(TEXT("Color"), UGSTN_KitPlaceholderLookSubsystem::ColourForKit(Kit));
			}
		}
	}
	// The blade and the trail in the kit's colour, like the collar (a component the pawn brought itself keeps its own colour)
	if (UGSTN_MoveReadabilityComponent* Readability = State.Readability.Get(); Readability && bHasKit)
	{
		Readability->Color = UGSTN_KitPlaceholderLookSubsystem::ColourForKit(Kit);
	}
	if (UStaticMeshComponent* Sword = State.Sword.Get())
	{
		Sword->SetHiddenInGame(!bHasKit || !KitCarriesSword(Kit.PrimaryAssetName.ToString(), GSTNGreybox::CVarSwordKits.GetValueOnGameThread()));
	}
	UE_LOG(LogGSTNGreybox, Log, TEXT("gstn.Greybox: %s kit look %s"), *GetNameSafe(Pawn), *Kit.ToString());
}

void UGSTN_GreyboxSubsystem::UpdateHandSword(USkeletalMeshComponent& Driver, FDriverState& State)
{
	USkeletalMeshComponent* Capsule = State.Capsule.Get();
	if (!Capsule || !HandSwordMesh.IsValid())
	{
		return;
	}
	const UAnimInstance* Anim = Driver.GetAnimInstance();
	const UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const bool bWield = Montage && NameHasPart(Montage->GetName(), GSTNGreybox::CVarSwordMoves.GetValueOnGameThread());
	UStaticMeshComponent* HandSword = State.HandSword.Get();
	if (bWield && !HandSword)
	{
		HandSword = NewObject<UStaticMeshComponent>(Driver.GetOwner(), TEXT("GSTN_GreyboxHandSword"), RF_Transient);
		HandSword->SetStaticMesh(HandSwordMesh.Get());
		HandSword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HandSword->SetGenerateOverlapEvents(false);
		// Placed in world space every frame from the capsule's drawn forearm, after the capsule's pose is final
		HandSword->SetupAttachment(Capsule);
		HandSword->SetUsingAbsoluteLocation(true);
		HandSword->SetUsingAbsoluteRotation(true);
		HandSword->SetUsingAbsoluteScale(true);
		HandSword->AddTickPrerequisiteComponent(Capsule);
		HandSword->RegisterComponent();
		State.HandSword = HandSword;
	}
	if (bWield != State.bWielding)
	{
		State.bWielding = bWield;
		State.LastBladeDir = FVector::ZeroVector;
		State.SwingNormal = FVector::ZeroVector;
		if (HandSword)
		{
			HandSword->SetHiddenInGame(!bWield);
		}
		// The sword cannot be on the back and in the hand: the back one comes back with the kit look when the move ends
		if (UStaticMeshComponent* Back = State.Sword.Get())
		{
			const bool bKitSword = State.bKitShown
				&& KitCarriesSword(State.ShownKit.PrimaryAssetName.ToString(), GSTNGreybox::CVarSwordKits.GetValueOnGameThread());
			Back->SetHiddenInGame(bWield || !bKitSword);
		}
	}
	if (!bWield || !HandSword)
	{
		return;
	}
	if (Capsule->GetBoneIndex(GSTNGreybox::HandBone) == INDEX_NONE || Capsule->GetBoneIndex(GSTNGreybox::ForearmBone) == INDEX_NONE)
	{
		HandSword->SetHiddenInGame(true);   // an older capsule mesh without the arm bones: no sword rather than one floating
		return;
	}
	FVector Hand = Capsule->GetBoneLocation(GSTNGreybox::HandBone);
	FVector Forearm = Capsule->GetBoneLocation(GSTNGreybox::ForearmBone);
	// Desktop run 2026-11-30: the F.S chop is two-handed and its hitboxes are on the body's axis, a sword in the right hand alone passed
	// beside them. Both hands together = the grip between them, the blade along the mean forearm
	if (Capsule->GetBoneIndex(GSTNGreybox::OffHandBone) != INDEX_NONE && Capsule->GetBoneIndex(GSTNGreybox::OffForearmBone) != INDEX_NONE)
	{
		const FVector OffHand = Capsule->GetBoneLocation(GSTNGreybox::OffHandBone);
		if (FVector::Dist(Hand, OffHand) < GSTNGreybox::TwoHandGripCm)
		{
			Hand = (Hand + OffHand) * 0.5;
			Forearm = (Forearm + Capsule->GetBoneLocation(GSTNGreybox::OffForearmBone)) * 0.5;
		}
	}
	// Desktop run 2 (2026-11-30): the capsule's hands stay a shoulder apart, so in F.S and F.S Aerial the blade ran 25-90 cm right of their
	// centred hitboxes. A centred move draws the sword in the plane of the facing through the body: the grip and the blade lose their sideways part
	const AActor* Owner = Driver.GetOwner();
	if (Owner && NameHasPart(Montage->GetName(), GSTNGreybox::CVarSwordCentredMoves.GetValueOnGameThread()))
	{
		const FVector Side = Owner->GetActorRightVector();
		Hand -= Side * FVector::DotProduct(Hand - Owner->GetActorLocation(), Side);
		Forearm -= Side * FVector::DotProduct(Forearm - Owner->GetActorLocation(), Side);
	}
	const FVector Blade = (Hand - Forearm).GetSafeNormal(UE_SMALL_NUMBER, Capsule->GetUpVector());
	if (!State.LastBladeDir.IsZero())
	{
		const FVector Turn = FVector::CrossProduct(State.LastBladeDir, Blade);
		if (Turn.Size() > GSTNGreybox::MinSwingRadians)
		{
			State.SwingNormal = Turn.GetSafeNormal();
		}
	}
	State.LastBladeDir = Blade;
	// Before the swing has moved: the plane of the body's facing (a vertical cut), its normal the character's right
	const FVector Right = Owner ? Owner->GetActorRightVector() : FVector::RightVector;
	const FQuat Rotation = HandSwordRotation(Blade, State.SwingNormal.IsZero() ? Right : State.SwingNormal, Right);
	HandSword->SetWorldLocationAndRotation(Hand - Blade * HandSwordGripCm, Rotation);
}

TStatId UGSTN_GreyboxSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGSTN_GreyboxSubsystem, STATGROUP_Tickables);
}
