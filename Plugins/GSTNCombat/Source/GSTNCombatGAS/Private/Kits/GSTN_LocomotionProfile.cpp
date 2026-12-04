// Combat ability-system layer: the kit's locomotion profile.

#include "Kits/GSTN_LocomotionProfile.h"

#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Loadout/GSTN_LoadoutAssembly.h"
#include "Loadout/GSTN_LoadoutExtensions.h"
#include "Loadout/GSTN_LoadoutModeRules.h"
#include "UObject/ObjectKey.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNLocomotionProfile, Log, All);

namespace
{
	/** What one pawn moves with: a tuning per weapon of its loadout and the weapon the combat tick says is active */
	struct FAttachedLocomotion
	{
		TArray<FGSTN_LocomotionSimTuning> PerWeapon;
		int32 ActiveWeapon = 0;
	};

	TMap<FObjectKey, FAttachedLocomotion>& Attached()
	{
		static TMap<FObjectKey, FAttachedLocomotion> Instance;
		return Instance;
	}

	/** Forgets the entries whose actor is gone (only when something is attached: never in a tick) */
	void Prune()
	{
		for (auto It = Attached().CreateIterator(); It; ++It)
		{
			if (!It.Key().ResolveObjectPtr())
			{
				It.RemoveCurrent();
			}
		}
	}

	/** The property names of the GASP walking mode (BP_MovementMode_Walking, a USmoothWalkingMode): gait variables, then Mover's own */
	/** A property the weapon layer may open or change: edited in the details panel, not derived (read-only, transient) */
	bool IsChangeable(const FProperty& Property)
	{
		return Property.HasAnyPropertyFlags(CPF_Edit) && !Property.HasAnyPropertyFlags(CPF_EditConst | CPF_Transient | CPF_Deprecated);
	}

	/** A leaf the layer reads and writes: a number, a yes/no or a choice */
	bool IsLeaf(const FProperty& Property)
	{
		return Property.IsA<FNumericProperty>() || Property.IsA<FBoolProperty>() || Property.IsA<FEnumProperty>();
	}

	/** A choice: an enum property, or a byte that carries an enum. Override only */
	const UEnum* GetLeafEnum(const FProperty& Property)
	{
		if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(&Property))
		{
			return EnumProperty->GetEnum();
		}
		const FByteProperty* ByteProperty = CastField<FByteProperty>(&Property);
		return ByteProperty ? ByteProperty->Enum.Get() : nullptr;
	}

	/** Splits "Name[3]" into Name and 3; no brackets = INDEX_NONE. False on a malformed segment */
	bool ParseSegment(const FString& Segment, FString& OutName, int32& OutIndex)
	{
		OutIndex = INDEX_NONE;
		int32 Open = INDEX_NONE;
		if (!Segment.FindChar(TEXT('['), Open))
		{
			OutName = Segment;
			return !OutName.IsEmpty();
		}
		if (!Segment.EndsWith(TEXT("]")) || Open == 0)
		{
			return false;
		}
		OutName = Segment.Left(Open);
		const FString Digits = Segment.Mid(Open + 1, Segment.Len() - Open - 2);
		if (Digits.IsEmpty() || !Digits.IsNumeric() || Digits.Contains(TEXT("-")) || Digits.Contains(TEXT(".")))
		{
			return false;
		}
		OutIndex = FCString::Atoi(*Digits);
		return true;
	}

	/**
	 * Follows Path from the profile object down to a leaf: struct members by name, array elements (dynamic or fixed) by index. Every step
	 * must be changeable. On success OutLeaf/OutAddress are the leaf property (the array's inner one for an element) and its value
	 */
	bool ResolvePath(const UGSTN_LocomotionProfile& Profile, const FString& Path, const FProperty*& OutLeaf, void*& OutAddress, FString& OutError)
	{
		TArray<FString> Segments;
		Path.ParseIntoArray(Segments, TEXT("."), false);
		if (Segments.IsEmpty())
		{
			OutError = TEXT("empty path");
			return false;
		}
		const UStruct* Struct = Profile.GetClass();
		void* Container = const_cast<UGSTN_LocomotionProfile*>(&Profile);
		for (int32 Step = 0; Step < Segments.Num(); ++Step)
		{
			FString Name;
			int32 Index = INDEX_NONE;
			if (!ParseSegment(Segments[Step], Name, Index))
			{
				OutError = FString::Printf(TEXT("'%s' is not a field name or name[index]"), *Segments[Step]);
				return false;
			}
			const FProperty* Property = FindFProperty<FProperty>(Struct, *Name);
			if (!Property || !IsChangeable(*Property))
			{
				OutError = FString::Printf(TEXT("'%s' is not a changeable field of %s"), *Name, *Struct->GetName());
				return false;
			}
			void* Address = nullptr;
			if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				FScriptArrayHelper Helper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Container));
				if (!Helper.IsValidIndex(Index))
				{
					OutError = FString::Printf(TEXT("'%s' needs an index from 0 to %d"), *Segments[Step], Helper.Num() - 1);
					return false;
				}
				Address = Helper.GetRawPtr(Index);
				Property = ArrayProperty->Inner;
			}
			else if (Property->ArrayDim > 1)
			{
				if (Index < 0 || Index >= Property->ArrayDim)
				{
					OutError = FString::Printf(TEXT("'%s' needs an index from 0 to %d"), *Segments[Step], Property->ArrayDim - 1);
					return false;
				}
				Address = Property->ContainerPtrToValuePtr<void>(Container, Index);
			}
			else
			{
				if (Index != INDEX_NONE)
				{
					OutError = FString::Printf(TEXT("'%s' is not an array"), *Name);
					return false;
				}
				Address = Property->ContainerPtrToValuePtr<void>(Container);
			}
			const bool bLast = Step == Segments.Num() - 1;
			if (bLast)
			{
				if (!IsLeaf(*Property))
				{
					OutError = FString::Printf(TEXT("'%s' is not a number, a yes/no or a choice"), *Path);
					return false;
				}
				OutLeaf = Property;
				OutAddress = Address;
				return true;
			}
			const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
			if (!StructProperty)
			{
				OutError = FString::Printf(TEXT("'%s' has no fields to open"), *Segments[Step]);
				return false;
			}
			Struct = StructProperty->Struct;
			Container = Address;
		}
		return false;
	}

	double ReadLeaf(const FProperty& Leaf, const void* Address)
	{
		if (const FBoolProperty* Bool = CastField<FBoolProperty>(&Leaf))
		{
			return Bool->GetPropertyValue(Address) ? 1.0 : 0.0;
		}
		if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(&Leaf))
		{
			return static_cast<double>(EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(Address));
		}
		const FNumericProperty* Numeric = CastField<FNumericProperty>(&Leaf);
		return Numeric->IsFloatingPoint() ? Numeric->GetFloatingPointPropertyValue(Address) : static_cast<double>(Numeric->GetSignedIntPropertyValue(Address));
	}

	/** Lists the changeable leaves under Struct (values at Container give the array lengths) */
	void CollectPaths(const UStruct* Struct, const void* Container, const FString& Prefix, bool bOwnFieldsOnly, int32 Depth, TArray<FString>& OutPaths)
	{
		if (Depth > 8)
		{
			return;
		}
		for (TFieldIterator<FProperty> It(Struct, bOwnFieldsOnly ? EFieldIteratorFlags::ExcludeSuper : EFieldIteratorFlags::IncludeSuper); It; ++It)
		{
			const FProperty* Property = *It;
			if (!IsChangeable(*Property))
			{
				continue;
			}
			const FString Name = Prefix.IsEmpty() ? Property->GetName() : Prefix + TEXT(".") + Property->GetName();
			auto Visit = [&](const FProperty& Element, const void* Address, const FString& ElementName)
			{
				if (IsLeaf(Element))
				{
					OutPaths.Add(ElementName);
				}
				else if (const FStructProperty* StructProperty = CastField<FStructProperty>(&Element))
				{
					CollectPaths(StructProperty->Struct, Address, ElementName, false, Depth + 1, OutPaths);
				}
			};
			if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				FScriptArrayHelper Helper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Container));
				for (int32 Index = 0; Index < Helper.Num(); ++Index)
				{
					Visit(*ArrayProperty->Inner, Helper.GetRawPtr(Index), FString::Printf(TEXT("%s[%d]"), *Name, Index));
				}
			}
			else if (Property->ArrayDim > 1)
			{
				for (int32 Index = 0; Index < Property->ArrayDim; ++Index)
				{
					Visit(*Property, Property->ContainerPtrToValuePtr<void>(Container, Index), FString::Printf(TEXT("%s[%d]"), *Name, Index));
				}
			}
			else
			{
				Visit(*Property, Property->ContainerPtrToValuePtr<void>(Container), Name);
			}
		}
	}

	void SetGaspDefaults(TArray<FName>& Speed, TArray<FName>& Acceleration, TArray<FName>& Turning, TArray<FName>& Brake)
	{
		Speed = { TEXT("RunSpeed"), TEXT("SprintSpeed") };
		Acceleration = { TEXT("RunAcceleration"), TEXT("SprintAcceleration") };
		Turning = { TEXT("TurningStrength"), TEXT("SprintTurnStrength") };
		Brake = { TEXT("Deceleration") };
	}
}

static_assert(sizeof(UGSTN_LocomotionProfile::Stages) / sizeof(FGSTN_RunStage) == UGSTN_LocomotionProfile::MaxRunStages, "MaxRunStages is the size of Stages");

UGSTN_LocomotionProfile::UGSTN_LocomotionProfile()
{
	RunStages = FGSTN_RunStagesTuning::MakeDefault();
	StageCount = FMath::Min(RunStages.Stages.Num(), MaxRunStages);
	for (int32 Index = 0; Index < StageCount; ++Index)
	{
		Stages[Index] = RunStages.Stages[Index];
	}
	SetGaspDefaults(SpeedProperties, AccelerationProperties, TurningProperties, BrakeProperties);
}

FGSTN_RunStage UGSTN_LocomotionProfile::GetStage(int32 Index) const
{
	return Index >= 0 && Index < MaxRunStages ? Stages[Index] : FGSTN_RunStage();
}

bool UGSTN_LocomotionProfile::SetStage(int32 Index, const FGSTN_RunStage& Stage)
{
	if (Index < 0 || Index >= MaxRunStages)
	{
		return false;
	}
	Modify();
	Stages[Index] = Stage;
	StagesLayoutVersion = 1;
	SyncLegacyStages();
	return true;
}

void UGSTN_LocomotionProfile::CopyStagesFrom(const UGSTN_LocomotionProfile* Source)
{
	if (!Source)
	{
		return;
	}
	Modify();
	StageCount = Source->StageCount;
	for (int32 Index = 0; Index < MaxRunStages; ++Index)
	{
		Stages[Index] = Source->Stages[Index];
	}
	StagesLayoutVersion = 1;
	SyncLegacyStages();
}

void UGSTN_LocomotionProfile::GetUsedStages(TArray<FGSTN_RunStage>& OutStages) const
{
	OutStages.Reset();
	for (int32 Index = 0; Index < FMath::Clamp(StageCount, 0, MaxRunStages); ++Index)
	{
		OutStages.Add(Stages[Index]);
	}
}

TArray<FVector2D> UGSTN_LocomotionProfile::GetRunStartCurveKeys() const
{
	TArray<FVector2D> Keys;
	if (const FRichCurve* Curve = RunStages.StartStamp.AccelerationCurve.GetRichCurveConst())
	{
		for (auto It = Curve->GetKeyIterator(); It; ++It)
		{
			Keys.Emplace(It->Time, It->Value);
		}
	}
	return Keys;
}

void UGSTN_LocomotionProfile::SetRunStartCurve(const TArray<FVector2D>& Keys, bool bStepped)
{
	Modify();
	FRuntimeFloatCurve& Curve = RunStages.StartStamp.AccelerationCurve;
	Curve.ExternalCurve = nullptr;
	Curve.EditorCurveData.Reset();
	for (const FVector2D& Key : Keys)
	{
		const FKeyHandle Handle = Curve.EditorCurveData.AddKey(static_cast<float>(FMath::Max(Key.X, 0.0)), static_cast<float>(Key.Y));
		Curve.EditorCurveData.SetKeyInterpMode(Handle, bStepped ? RCIM_Constant : RCIM_Linear);
	}
}

bool UGSTN_LocomotionProfile::TryConvertRunStartStampToCurve()
{
	FGSTN_RunStartStampTuning Converted = RunStages.StartStamp;
	if (!Converted.ConvertLegacyToCurve())
	{
		return false;
	}
	Modify();
	RunStages.StartStamp = Converted;
	UE_LOG(LogGSTNLocomotionProfile, Display, TEXT("%s: run start stamp converted to a curve (%d frames)"), *GetPathName(), Converted.GetLength());
	return true;
}

void UGSTN_LocomotionProfile::ConvertRunStartStampToCurve()
{
	if (!TryConvertRunStartStampToCurve())
	{
		UE_LOG(LogGSTNLocomotionProfile, Display, TEXT("%s: nothing to convert (the curve has keys, or the stamp is off)"), *GetPathName());
	}
#if WITH_EDITOR
	// The details panel shows the new keys and a Blueprint class's children see the change
	FPropertyChangedEvent Changed(FindFProperty<FProperty>(StaticClass(), GET_MEMBER_NAME_CHECKED(UGSTN_LocomotionProfile, RunStages)));
	PostEditChangeProperty(Changed);
#endif
}

void UGSTN_LocomotionProfile::SyncLegacyStages()
{
	GetUsedStages(RunStages.Stages);
}

void UGSTN_LocomotionProfile::MigrateLegacyStages()
{
	if (StagesLayoutVersion >= 1 || HasAnyFlags(RF_ClassDefaultObject))
	{
		return;
	}
	const int32 Count = RunStages.Stages.Num();
	if (Count > MaxRunStages)
	{
		UE_LOG(LogGSTNLocomotionProfile, Warning, TEXT("%s: %d run stages, only the first %d are kept"), *GetPathName(), Count, MaxRunStages);
	}
	StageCount = FMath::Min(Count, MaxRunStages);
	for (int32 Index = 0; Index < MaxRunStages; ++Index)
	{
		Stages[Index] = Index < StageCount ? RunStages.Stages[Index] : FGSTN_RunStage();
	}
	StagesLayoutVersion = 1;
}

FGSTN_LocomotionSimTuning FGSTN_LocomotionSimTuning::FromProfile(const UGSTN_LocomotionProfile& Profile)
{
	FGSTN_LocomotionSimTuning Tuning;
	Tuning.RunStages = Profile.RunStages;
	// The slots are the stages; the old list in RunStages is only kept for assets not moved yet and for tools
	Profile.GetUsedStages(Tuning.RunStages.Stages);
	Tuning.SpeedProperties = Profile.SpeedProperties;
	Tuning.AccelerationProperties = Profile.AccelerationProperties;
	Tuning.TurningProperties = Profile.TurningProperties;
	Tuning.BrakeProperties = Profile.BrakeProperties;
	Tuning.AnalogWalk = Profile.AnalogWalk;
	Tuning.AirSpeedProperties = Profile.AirSpeedProperties;
	Tuning.AirControlProperties = Profile.AirControlProperties;
	// Derived on every machine from the same data, so host and clients jump alike
	Tuning.JumpDesigner = Profile.JumpDesigner;
	if (Tuning.JumpDesigner.bEnabled)
	{
		FGSTN_JumpDesigner::Refresh(Tuning.JumpDesigner);
	}
	Tuning.bWallFromProfile = Profile.bWallFromProfile;
	Tuning.WallSlide = Profile.WallSlide;
	Tuning.WallBrake = Profile.WallBrake;
	Tuning.WallJump = Profile.WallJump;
	return Tuning;
}

void UGSTN_LocomotionProfile::PostLoad()
{
	Super::PostLoad();
	MigrateLegacyStages();
	SyncLegacyStages();
	FGSTN_JumpDesigner::Refresh(JumpDesigner);
}

#if WITH_EDITOR
void UGSTN_LocomotionProfile::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	// An edited asset is on the slots from now on, and the old list follows them
	StagesLayoutVersion = 1;
	SyncLegacyStages();
	// The read-only derived fields follow every edit
	FGSTN_JumpDesigner::Refresh(JumpDesigner);
}
#endif

const UGSTN_LocomotionProfile& FGSTN_LocomotionKitExtension::ResolveProfile() const
{
	if (!ProfileClass.IsNull())
	{
		if (const UClass* Class = ProfileClass.LoadSynchronous())
		{
			return *Class->GetDefaultObject<UGSTN_LocomotionProfile>();
		}
		UE_LOG(LogGSTNLocomotionProfile, Warning, TEXT("Locomotion profile class %s does not load: falling back to the profile asset"), *ProfileClass.ToString());
	}
	const UGSTN_LocomotionProfile* Asset = Profile.IsNull() ? nullptr : Profile.LoadSynchronous();
	return Asset ? *Asset : *GetDefault<UGSTN_LocomotionProfile>();
}

TArray<FString> UGSTN_LocomotionLayerLibrary::GetChangeablePaths()
{
	TArray<FString> Paths;
	const UGSTN_LocomotionProfile* Defaults = GetDefault<UGSTN_LocomotionProfile>();
	CollectPaths(UGSTN_LocomotionProfile::StaticClass(), Defaults, FString(), true, 0, Paths);
	return Paths;
}

bool UGSTN_LocomotionLayerLibrary::GetValue(const UGSTN_LocomotionProfile& Profile, const FString& Path, double& OutValue)
{
	const FProperty* Leaf = nullptr;
	void* Address = nullptr;
	FString Error;
	if (!ResolvePath(Profile, Path, Leaf, Address, Error))
	{
		return false;
	}
	OutValue = ReadLeaf(*Leaf, Address);
	return true;
}

TArray<FString> UGSTN_LocomotionLayerLibrary::ApplyChanges(UGSTN_LocomotionProfile& Profile, TConstArrayView<FGSTN_LocomotionValueChange> Changes)
{
	TArray<FString> Problems;
	for (const FGSTN_LocomotionValueChange& Change : Changes)
	{
		const FProperty* Leaf = nullptr;
		void* Address = nullptr;
		FString Error;
		if (!ResolvePath(Profile, Change.Path, Leaf, Address, Error))
		{
			Problems.Add(FString::Printf(TEXT("%s: %s"), *Change.Path, *Error));
			continue;
		}
		const bool bChoice = Leaf->IsA<FBoolProperty>() || GetLeafEnum(*Leaf) != nullptr;
		if (bChoice && Change.Op != EGSTN_LocomotionChangeOp::Override)
		{
			Problems.Add(FString::Printf(TEXT("%s: a yes/no or a choice can only be overridden"), *Change.Path));
			continue;
		}
		// Plain double math on values every machine holds alike: the same data gives the same tuning on host and clients. No clamp to the
		// panel's ClampMin/ClampMax: that metadata exists in the editor only, and a cooked client must compute what the editor computes
		const double Kit = ReadLeaf(*Leaf, Address);
		const double Value = static_cast<double>(Change.Value);
		const double Result = Change.Op == EGSTN_LocomotionChangeOp::Multiply ? Kit * Value
			: Change.Op == EGSTN_LocomotionChangeOp::Add ? Kit + Value : Value;
		if (const FBoolProperty* Bool = CastField<FBoolProperty>(Leaf))
		{
			Bool->SetPropertyValue(Address, Result != 0.0);
		}
		else if (const UEnum* Enum = GetLeafEnum(*Leaf))
		{
			const int64 EnumValue = static_cast<int64>(FMath::RoundToDouble(Result));
			if (!Enum->IsValidEnumValue(EnumValue))
			{
				Problems.Add(FString::Printf(TEXT("%s: %lld is not a value of %s"), *Change.Path, EnumValue, *Enum->GetName()));
				continue;
			}
			if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Leaf))
			{
				EnumProperty->GetUnderlyingProperty()->SetIntPropertyValue(Address, EnumValue);
			}
			else
			{
				CastField<FNumericProperty>(Leaf)->SetIntPropertyValue(Address, EnumValue);
			}
		}
		else
		{
			const FNumericProperty* Numeric = CastField<FNumericProperty>(Leaf);
			if (Numeric->IsFloatingPoint())
			{
				Numeric->SetFloatingPointPropertyValue(Address, Result);
			}
			else
			{
				Numeric->SetIntPropertyValue(Address, static_cast<int64>(FMath::RoundToDouble(Result)));
			}
		}
	}
	return Problems;
}

const FGSTN_LocomotionSimTuning* FGSTN_LocomotionAttach::Find(const AActor* Owner)
{
	const FAttachedLocomotion* Entry = Owner ? Attached().Find(FObjectKey(Owner)) : nullptr;
	if (!Entry || Entry->PerWeapon.IsEmpty())
	{
		return nullptr;
	}
	return &Entry->PerWeapon[Entry->PerWeapon.IsValidIndex(Entry->ActiveWeapon) ? Entry->ActiveWeapon : 0];
}

void FGSTN_LocomotionAttach::Apply(const AActor* Owner, const FGSTN_LocomotionSimTuning& Tuning)
{
	TArray<FGSTN_LocomotionSimTuning> One;
	One.Add(Tuning);
	Apply(Owner, MoveTemp(One));
}

void FGSTN_LocomotionAttach::Apply(const AActor* Owner, TArray<FGSTN_LocomotionSimTuning>&& PerWeapon)
{
	if (!Owner || PerWeapon.IsEmpty())
	{
		return;
	}
	Prune();
	FAttachedLocomotion& Entry = Attached().FindOrAdd(FObjectKey(Owner));
	Entry.PerWeapon = MoveTemp(PerWeapon);
	if (!Entry.PerWeapon.IsValidIndex(Entry.ActiveWeapon))
	{
		Entry.ActiveWeapon = 0;
	}
}

void FGSTN_LocomotionAttach::SetActiveWeapon(const AActor* Owner, int32 WeaponIndex)
{
	if (FAttachedLocomotion* Entry = Owner ? Attached().Find(FObjectKey(Owner)) : nullptr)
	{
		Entry->ActiveWeapon = WeaponIndex;
	}
}

void FGSTN_LocomotionAttach::Clear(const AActor* Owner)
{
	if (Owner)
	{
		Attached().Remove(FObjectKey(Owner));
	}
}

void FGSTN_LocomotionAttach::Reset()
{
	Attached().Reset();
}

const FGSTN_LocomotionKitExtension* FGSTN_LocomotionLoadout::FindKitExtension(const UGSTN_PrimaryKitDefinition* Kit)
{
	return Kit ? Kit->Extensions.Find<FGSTN_LocomotionKitExtension>() : nullptr;
}

const FGSTN_LocomotionWeaponExtension* FGSTN_LocomotionLoadout::FindWeaponExtension(const UGSTN_WeaponDefinition* Weapon)
{
	return Weapon ? Weapon->Extensions.Find<FGSTN_LocomotionWeaponExtension>() : nullptr;
}

void FGSTN_LocomotionLoadout::BuildPerWeapon(const UGSTN_LocomotionProfile& KitProfile, TConstArrayView<const UGSTN_WeaponDefinition*> Weapons, bool bSupportLayers,
	TArray<FGSTN_LocomotionSimTuning>& OutPerWeapon, TArray<FString>* OutWarnings)
{
	OutPerWeapon.Reset();
	const FGSTN_LocomotionSimTuning KitTuning = FGSTN_LocomotionSimTuning::FromProfile(KitProfile);
	for (int32 Index = 0; Index < Weapons.Num(); ++Index)
	{
		const UGSTN_WeaponDefinition* Weapon = Weapons[Index];
		const FGSTN_LocomotionWeaponExtension* Layer = FindWeaponExtension(Weapon);
		if (!Layer || Layer->Changes.IsEmpty() || (Index > 0 && !bSupportLayers))
		{
			OutPerWeapon.Add(KitTuning);
			continue;
		}
		// A transient copy of the kit's profile (its class defaults or its asset) takes the changes: the asset and the class are never touched.
		// FromProfile refreshes the derived jump values, so a layer that changes the jump height changes the take-off speed and gravities too
		UGSTN_LocomotionProfile* Copy = NewObject<UGSTN_LocomotionProfile>(GetTransientPackage(), KitProfile.GetClass(), NAME_None, RF_Transient,
			const_cast<UGSTN_LocomotionProfile*>(&KitProfile));
		const TArray<FString> Problems = UGSTN_LocomotionLayerLibrary::ApplyChanges(*Copy, Layer->Changes);
		if (OutWarnings)
		{
			for (const FString& Problem : Problems)
			{
				OutWarnings->Add(FString::Printf(TEXT("%s locomotion layer: %s"), *GetNameSafe(Weapon), *Problem));
			}
		}
		OutPerWeapon.Add(FGSTN_LocomotionSimTuning::FromProfile(*Copy));
		Copy->MarkAsGarbage();
	}
	if (OutPerWeapon.IsEmpty())
	{
		OutPerWeapon.Add(KitTuning);
	}
}

void FGSTN_LocomotionLoadout::AttachFromLoadout(const FGSTN_LoadoutExtensionContext& Context, FGSTN_CompileInput& Input)
{
	const UActorComponent* Component = Cast<UActorComponent>(Context.WorldContext);
	const AActor* Owner = Component ? Component->GetOwner() : nullptr;
	const FGSTN_LocomotionKitExtension* Extension = FindKitExtension(Context.Resolved ? Context.Resolved->Kit : nullptr);
	if (!Extension)
	{
		if (Owner)
		{
			FGSTN_LocomotionAttach::Clear(Owner);
		}
		return;
	}
	// Loaded here, where the loadout is compiled, never in a tick
	const UGSTN_LocomotionProfile& Used = Extension->ResolveProfile();
	// The boost command has no ability, so the table would drop it: it enters as a query command (slot from the kit's command set, the
	// button stays in the input data). Before the owner check, so a tool's compile builds the same table as the pawn's
	if (Used.RunStages.BoostCommand.IsValid())
	{
		Input.Kit.QueryCommands.AddUnique(Used.RunStages.BoostCommand);
	}
	if (!Owner)
	{
		// A tool or a test compiles without a pawn
		return;
	}
	// One tuning per weapon, the same list on every machine: the weapons come from the resolved loadout and the rule from the match's rules,
	// both shared. KitOnly (support weapons never change stats) leaves the support weapons on the kit's values, as it does for their stats
	const bool bSupportLayers = UGSTN_LoadoutModeRules::Get().SupportWeaponStats != EGSTN_SupportWeaponStats::KitOnly;
	TArray<FGSTN_LocomotionSimTuning> PerWeapon;
	TArray<FString> Warnings;
	BuildPerWeapon(Used, Context.Resolved->Weapons, bSupportLayers, PerWeapon, &Warnings);
	for (const FString& Warning : Warnings)
	{
		UE_LOG(LogGSTNLocomotionProfile, Warning, TEXT("%s: %s"), *Owner->GetName(), *Warning);
	}
	FGSTN_LocomotionAttach::Apply(Owner, MoveTemp(PerWeapon));
}

FName FGSTN_LocomotionLoadout::GetLoadoutExtensionId()
{
	static const FName Id(TEXT("GSTNLocomotion"));
	return Id;
}
