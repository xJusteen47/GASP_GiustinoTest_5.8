// Editor tooling of GSTN Combat (editor only; the runtime never depends on it).
//
// The executor of the move-as-asset migration plan (phase 4). The plan (Tools/GAS/move_migration_plan.json) says, for each move asset, its folder,
// Kind, Behaviour, variants (an existing TL_, or the inline timeline of a class copied into a new TL_), phases and active variant, and which kit and
// weapon bindings move from the class to the move. Idempotent: an asset that already says what the plan says is left alone and not saved; an extracted
// TL_ that exists must hold the same data as its source (else the move is refused, never overwritten). It never saves a TL_ it did not create in this
// run, nor a package of the plan's protected list (the assets of the approved/* tags). -DryRun saves nothing.

#include "Migration/GSTN_MoveMigration.h"

#include "Abilities/GameplayAbility.h"
#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "GameplayEffect.h"
#include "GSTNCombatEditorModule.h"
#include "HAL/FileManager.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "Kits/GSTN_PrimaryKitDefinition.h"
#include "Kits/GSTN_WeaponDefinition.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Moves/GSTN_MoveVariantOps.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Timeline/GSTN_CombatTimeline.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace GSTNMovePlan
{
	struct FRun
	{
		bool bDryRun = true;
		TArray<FString> Lines;
		int32 Errors = 0;
		/** Packages this run made or changed, to save at the end */
		TArray<UPackage*> ToSave;
		/** Packages created in this run (a TL_ may be saved only if it is one of these) */
		TSet<FName> Created;
		TSet<FString> Protected;
		/** Timelines this plan made in an earlier run and may write again when their data differs (never a committed one: the plan lists them) */
		TSet<FString> Replaceable;

		void Log(const FString& Line)
		{
			Lines.Add(Line);
			UE_LOG(LogGSTNCombatEditor, Display, TEXT("[move plan] %s"), *Line);
		}

		void Error(const FString& Line)
		{
			++Errors;
			Log(TEXT("ERROR ") + Line);
		}
	};

	FString PackageOf(const FString& ObjectPath)
	{
		return FPackageName::ObjectPathToPackageName(ObjectPath);
	}

	bool PackageExists(const FString& PackageName)
	{
		return FPackageName::DoesPackageExist(PackageName) || FindPackage(nullptr, *PackageName) != nullptr;
	}

	UClass* LoadClass(const FString& Path)
	{
		return Path.IsEmpty() ? nullptr : TSoftClassPtr<UObject>(FSoftObjectPath(Path)).LoadSynchronous();
	}

	const UGSTN_GA_BaseCombat* Defaults(const FString& ClassPath)
	{
		UClass* Class = LoadClass(ClassPath);
		return Class ? Cast<UGSTN_GA_BaseCombat>(Class->GetDefaultObject()) : nullptr;
	}

	/**
	 * The timeline at Folder/Name holding exactly Data: the existing one when its data hashes the same, a new one otherwise. Null (with an error)
	 * when one exists with other data: the plan never overwrites a TL_
	 */
	UGSTN_CombatTimeline* ExtractTimeline(FRun& Run, const FString& Folder, const FString& Name, const FGSTN_CombatTimelineData& Data, const FString& What)
	{
		const FString PackageName = Folder / Name;
		const FString ObjectPath = PackageName + TEXT(".") + Name;
		if (PackageExists(PackageName))
		{
			UGSTN_CombatTimeline* Existing = Cast<UGSTN_CombatTimeline>(FSoftObjectPath(ObjectPath).TryLoad());
			if (!Existing)
			{
				Run.Error(FString::Printf(TEXT("%s exists and is not a timeline"), *PackageName));
				return nullptr;
			}
			if (FGSTN_MoveVariantOps::HashTimeline(Existing->Data) != FGSTN_MoveVariantOps::HashTimeline(Data))
			{
				if (!Run.Replaceable.Contains(PackageName))
				{
					Run.Error(FString::Printf(TEXT("%s exists with other data than %s: left as it is, the move is not made"), *PackageName, *What));
					return nullptr;
				}
				Run.Log(FString::Printf(TEXT("%s %s (listed as replaceable: = %s, hash %s)"), Run.bDryRun ? TEXT("would rewrite") : TEXT("rewrite"), *PackageName, *What,
					*FGSTN_MoveVariantOps::HashTimeline(Data)));
				Existing->Modify();
				Existing->Data = Data;
				Run.Created.Add(Existing->GetOutermost()->GetFName());
				if (!Run.bDryRun)
				{
					Existing->MarkPackageDirty();
					Run.ToSave.AddUnique(Existing->GetOutermost());
				}
				return Existing;
			}
			Run.Log(FString::Printf(TEXT("same %s (= %s)"), *PackageName, *What));
			return Existing;
		}
		Run.Log(FString::Printf(TEXT("%s %s (copy of %s, hash %s)"), Run.bDryRun ? TEXT("would create") : TEXT("create"), *PackageName, *What,
			*FGSTN_MoveVariantOps::HashTimeline(Data)));
		UPackage* Package = CreatePackage(*PackageName);
		UGSTN_CombatTimeline* Timeline = NewObject<UGSTN_CombatTimeline>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
		Timeline->Data = Data;
		Run.Created.Add(Package->GetFName());
		if (!Run.bDryRun)
		{
			FAssetRegistryModule::AssetCreated(Timeline);
			Package->MarkPackageDirty();
			Run.ToSave.AddUnique(Package);
		}
		return Timeline;
	}

	/** An existing timeline asset, never changed */
	UGSTN_CombatTimeline* ExistingTimeline(FRun& Run, const FString& ObjectPath)
	{
		UGSTN_CombatTimeline* Timeline = Cast<UGSTN_CombatTimeline>(FSoftObjectPath(ObjectPath).TryLoad());
		if (!Timeline)
		{
			Run.Error(FString::Printf(TEXT("timeline %s does not load"), *ObjectPath));
		}
		return Timeline;
	}

	/** The timeline a plan entry names: {"timeline": path} or {"inlineFrom": class, ["key": named key], "newTimeline": name} */
	UGSTN_CombatTimeline* ResolveTimeline(FRun& Run, const FJsonObject& Entry, const FString& Folder)
	{
		FString Path;
		if (Entry.TryGetStringField(TEXT("timeline"), Path) && !Path.IsEmpty())
		{
			return ExistingTimeline(Run, Path);
		}
		FString From;
		FString NewName;
		Entry.TryGetStringField(TEXT("inlineFrom"), From);
		Entry.TryGetStringField(TEXT("newTimeline"), NewName);
		// A copy of an existing TL_ next to the move (a _Sandbox timeline: game content may not reference _Sandbox). The source is only read
		FString CopyOf;
		if (Entry.TryGetStringField(TEXT("copyOf"), CopyOf) && !CopyOf.IsEmpty())
		{
			const UGSTN_CombatTimeline* Source = ExistingTimeline(Run, CopyOf);
			if (!Source || NewName.IsEmpty())
			{
				return nullptr;
			}
			FGSTN_CombatTimelineData Data = Source->Data;
			// The copy may play the copy of its montage (the montages of _Sandbox move to the move's folder with their timelines)
			FString Montage;
			if (Entry.TryGetStringField(TEXT("montage"), Montage) && !Montage.IsEmpty())
			{
				Data.Montage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(Montage));
				if (!Run.bDryRun && !Data.Montage.LoadSynchronous())
				{
					Run.Error(TEXT("montage does not load: ") + Montage);
					return nullptr;
				}
			}
			// A starting timeline for another clip: its frames stretched by To/From (the two clips' lengths in frames). Rough on purpose: the windows,
			// the hitbox keys and the main frame numbers follow, the baked sockets are dropped (another clip); the result is a Draft to retune
			const TArray<TSharedPtr<FJsonValue>>* Retime = nullptr;
			if (Entry.TryGetArrayField(TEXT("retimeFrames"), Retime) && Retime->Num() == 2)
			{
				const double Scale = (*Retime)[1]->AsNumber() / FMath::Max((*Retime)[0]->AsNumber(), 1.0);
				auto S = [Scale](int32 Frame) { return Frame < 0 ? Frame : FMath::RoundToInt32(Frame * Scale); };
				Data.TotalFrames = S(Data.TotalFrames);
				Data.FirstActionableFrame = S(Data.FirstActionableFrame);
				Data.TakeoffFromFrame = S(Data.TakeoffFromFrame);
				Data.TakeoffUntilFrame = S(Data.TakeoffUntilFrame);
				Data.TurnUntilFrame = S(Data.TurnUntilFrame);
				for (TInstancedStruct<FGSTN_TimelineTrack>& Instance : Data.Tracks)
				{
					if (FGSTN_TimelineTrack* Track = Instance.GetMutablePtr<FGSTN_TimelineTrack>())
					{
						Track->StartFrame = S(Track->StartFrame);
						Track->EndFrame = FMath::Max(Track->StartFrame + 1, S(Track->EndFrame));
					}
					if (FGSTN_TimelineTrack_Hitbox* Hits = Instance.GetMutablePtr<FGSTN_TimelineTrack_Hitbox>())
					{
						for (FGSTN_HitboxSpec& Spec : Hits->Hitboxes)
						{
							for (FGSTN_HitboxKey& Key : Spec.Keys)
							{
								Key.Frame = S(Key.Frame);
							}
						}
					}
				}
				Data.BakedSockets.Reset();
				Data.BakeInfo = FGSTN_BakeInfo();
				Run.Log(FString::Printf(TEXT("%s: frames x%.3f (%s), baked sockets dropped"), *NewName, Scale, *CopyOf));
			}
			return ExtractTimeline(Run, Folder, NewName, Data, FPackageName::ObjectPathToObjectName(CopyOf) + (Montage.IsEmpty() ? FString() : TEXT(" on ") + FPackageName::ObjectPathToObjectName(Montage)));
		}
		const UGSTN_GA_BaseCombat* Source = Defaults(From);
		if (!Source || NewName.IsEmpty())
		{
			Run.Error(FString::Printf(TEXT("cannot extract from %s into %s"), *From, *NewName));
			return nullptr;
		}
		FString Key;
		if (Entry.TryGetStringField(TEXT("key"), Key) && !Key.IsEmpty())
		{
			const FGSTN_CombatTimelineData* Named = Source->NamedTimelines.Find(FName(*Key));
			if (!Named)
			{
				Run.Error(FString::Printf(TEXT("%s has no named timeline %s"), *From, *Key));
				return nullptr;
			}
			return ExtractTimeline(Run, Folder, NewName, *Named, FPackageName::ObjectPathToObjectName(From) + TEXT(".NamedTimelines[") + Key + TEXT("]"));
		}
		return ExtractTimeline(Run, Folder, NewName, Source->Timeline, FPackageName::ObjectPathToObjectName(From) + TEXT(".Timeline"));
	}

	EGSTN_MoveKind ParseKind(const FString& Text)
	{
		if (Text == TEXT("WithGraph")) { return EGSTN_MoveKind::WithGraph; }
		if (Text == TEXT("Phased")) { return EGSTN_MoveKind::Phased; }
		if (Text == TEXT("Stance")) { return EGSTN_MoveKind::Stance; }
		return EGSTN_MoveKind::Data;
	}

	EGSTN_MoveVariantState ParseState(const FString& Text)
	{
		if (Text == TEXT("InReview")) { return EGSTN_MoveVariantState::InReview; }
		if (Text == TEXT("Approved")) { return EGSTN_MoveVariantState::Approved; }
		return EGSTN_MoveVariantState::Draft;
	}

	const FGameplayTagContainer* FindTags(const UObject& Object, std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* Name : Names)
		{
			if (const FStructProperty* Property = FindFProperty<FStructProperty>(Object.GetClass(), Name); Property && Property->Struct == FGameplayTagContainer::StaticStruct())
			{
				return Property->ContainerPtrToValuePtr<FGameplayTagContainer>(&Object);
			}
		}
		return nullptr;
	}

	TSubclassOf<UGameplayEffect> FindEffect(const UObject& Object, const TCHAR* Name)
	{
		const FClassProperty* Property = FindFProperty<FClassProperty>(UGameplayAbility::StaticClass(), Name);
		return Property ? TSubclassOf<UGameplayEffect>(Cast<UClass>(Property->GetObjectPropertyValue_InContainer(&Object))) : TSubclassOf<UGameplayEffect>();
	}

	/** The text of the fields the plan sets, to tell whether an existing move already says it */
	FString Describe(const UGSTN_MoveDefinition& Move)
	{
		FString Out = FString::Printf(TEXT("kind=%d behaviour=%s active=%s cost=%s cooldown=%s tags=%s owned=%s req=%s blocked=%s\n"), static_cast<int32>(Move.Kind), *Move.Behaviour.ToString(),
			*Move.ActiveVariant.ToString(), *GetNameSafe(Move.CostEffect.Get()), *GetNameSafe(Move.CooldownEffect.Get()), *Move.MoveTags.ToStringSimple(), *Move.ActivationOwnedTags.ToStringSimple(),
			*Move.ActivationRequiredTags.ToStringSimple(), *Move.ActivationBlockedTags.ToStringSimple());
		for (const FGSTN_MoveVariant& Variant : Move.Variants)
		{
			TArray<FName> Phases;
			Variant.Phases.GetKeys(Phases);
			Phases.Sort(FNameLexicalLess());
			Out += FString::Printf(TEXT("variant %s %s state=%d hash=%s note=%s phases="), *Variant.Label.ToString(), *Variant.Timeline.ToString(), static_cast<int32>(Variant.State),
				*Variant.ApprovalHash, *Variant.Note);
			for (const FName Phase : Phases)
			{
				Out += Phase.ToString() + TEXT(":") + Variant.Phases.FindChecked(Phase).ToString() + TEXT(";");
			}
			Out += TEXT("\n");
		}
		return Out;
	}

	void RunMove(FRun& Run, const FJsonObject& Plan)
	{
		const FString Name = Plan.GetStringField(TEXT("name"));
		const FString Folder = Plan.GetStringField(TEXT("folder"));
		const FString PackageName = Folder / Name;
		Run.Log(TEXT("-- ") + PackageName);

		// The desired move, built in a transient object and compared with the asset
		UGSTN_MoveDefinition* Desired = NewObject<UGSTN_MoveDefinition>(GetTransientPackage(), NAME_None, RF_Transient);
		Desired->Kind = ParseKind(Plan.GetStringField(TEXT("kind")));
		FString Behaviour;
		Plan.TryGetStringField(TEXT("behaviour"), Behaviour);
		if (!Behaviour.IsEmpty())
		{
			if (!LoadClass(Behaviour))
			{
				Run.Error(TEXT("behaviour does not load: ") + Behaviour);
				return;
			}
			Desired->Behaviour = TSoftClassPtr<UGameplayAbility>(FSoftObjectPath(Behaviour));
		}
		FString GasFrom;
		if (Plan.TryGetStringField(TEXT("gasFrom"), GasFrom) && !GasFrom.IsEmpty())
		{
			// Data only on GSTN_GA_TimelineMove: the move carries what the class carried (cost, cooldown, the GAS tags)
			const UClass* Class = LoadClass(GasFrom);
			const UObject* Source = Class ? Class->GetDefaultObject() : nullptr;
			if (!Source)
			{
				Run.Error(TEXT("gasFrom does not load: ") + GasFrom);
				return;
			}
			Desired->CostEffect = FindEffect(*Source, TEXT("CostGameplayEffectClass"));
			Desired->CooldownEffect = FindEffect(*Source, TEXT("CooldownGameplayEffectClass"));
			if (const FGameplayTagContainer* Tags = FindTags(*Source, { TEXT("AssetTags"), TEXT("AbilityTags") }))
			{
				Desired->MoveTags = *Tags;
			}
			if (const FGameplayTagContainer* Tags = FindTags(*Source, { TEXT("ActivationOwnedTags") }))
			{
				Desired->ActivationOwnedTags = *Tags;
			}
			if (const FGameplayTagContainer* Tags = FindTags(*Source, { TEXT("ActivationRequiredTags") }))
			{
				Desired->ActivationRequiredTags = *Tags;
			}
			if (const FGameplayTagContainer* Tags = FindTags(*Source, { TEXT("ActivationBlockedTags") }))
			{
				Desired->ActivationBlockedTags = *Tags;
			}
		}
		Desired->ActiveVariant = FName(*Plan.GetStringField(TEXT("active")));

		const UGSTN_MoveDefinition* Existing = PackageExists(PackageName) ? Cast<UGSTN_MoveDefinition>(FSoftObjectPath(PackageName + TEXT(".") + Name).TryLoad()) : nullptr;
		const int32 ErrorsBefore = Run.Errors;
		for (const TSharedPtr<FJsonValue>& Value : Plan.GetArrayField(TEXT("variants")))
		{
			const FJsonObject& Entry = *Value->AsObject();
			FGSTN_MoveVariant& Variant = Desired->Variants.AddDefaulted_GetRef();
			Variant.Label = FName(*Entry.GetStringField(TEXT("label")));
			Entry.TryGetStringField(TEXT("note"), Variant.Note);
			Variant.State = ParseState(Entry.GetStringField(TEXT("state")));
			// An approved variant already in the move stays exactly as it is (owner rule 5)
			if (const FGSTN_MoveVariant* Kept = Existing ? Existing->Variants.FindByPredicate([&Variant](const FGSTN_MoveVariant& V) { return V.Label == Variant.Label; }) : nullptr;
				Kept && FGSTN_MoveVariantOps::IsReadOnly(*Kept))
			{
				Variant = *Kept;
				continue;
			}
			UGSTN_CombatTimeline* Main = ResolveTimeline(Run, Entry, Folder);
			Variant.Timeline = Main;
			const TSharedPtr<FJsonObject>* Phases = nullptr;
			if (Entry.TryGetObjectField(TEXT("phases"), Phases))
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Phase : (*Phases)->Values)
				{
					Variant.Phases.Add(FName(*Phase.Key), ResolveTimeline(Run, *Phase.Value->AsObject(), Folder));
				}
			}
			if (Variant.State == EGSTN_MoveVariantState::Approved)
			{
				FText Error;
				if (!FGSTN_MoveVariantOps::ComputeVariantHash(Variant, Variant.ApprovalHash, &Error))
				{
					Run.Error(FString::Printf(TEXT("%s %s: no approval hash (%s)"), *Name, *Variant.Label.ToString(), *Error.ToString()));
				}
			}
		}
		if (Run.Errors != ErrorsBefore)
		{
			Run.Error(TEXT("move not made: ") + PackageName);
			return;
		}
		TArray<FText> MoveErrors;
		TArray<FText> MoveWarnings;
		Desired->Validate(MoveErrors, MoveWarnings);
		for (const FText& Error : MoveErrors)
		{
			Run.Error(Name + TEXT(": ") + Error.ToString());
		}
		if (!MoveErrors.IsEmpty())
		{
			return;
		}

		if (Existing && Describe(*Existing) == Describe(*Desired))
		{
			Run.Log(TEXT("same ") + PackageName);
			return;
		}
		Run.Log(FString::Printf(TEXT("%s %s:\n%s"), Existing ? TEXT("update") : (Run.bDryRun ? TEXT("would create") : TEXT("create")), *PackageName, *Describe(*Desired)));
		if (Run.bDryRun)
		{
			return;
		}
		UPackage* Package = CreatePackage(*PackageName);
		UGSTN_MoveDefinition* Move = const_cast<UGSTN_MoveDefinition*>(Existing);
		if (!Move)
		{
			Move = NewObject<UGSTN_MoveDefinition>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
			FAssetRegistryModule::AssetCreated(Move);
			Run.Created.Add(Package->GetFName());
		}
		Move->Kind = Desired->Kind;
		Move->Behaviour = Desired->Behaviour;
		Move->Variants = Desired->Variants;
		Move->ActiveVariant = Desired->ActiveVariant;
		Move->CostEffect = Desired->CostEffect;
		Move->CooldownEffect = Desired->CooldownEffect;
		Move->MoveTags = Desired->MoveTags;
		Move->ActivationOwnedTags = Desired->ActivationOwnedTags;
		Move->ActivationRequiredTags = Desired->ActivationRequiredTags;
		Move->ActivationBlockedTags = Desired->ActivationBlockedTags;
		Package->MarkPackageDirty();
		Run.ToSave.AddUnique(Package);
	}

	/**
	 * A copy of an asset (an animation sequence, a montage) at the package To, made with the editor's Duplicate; an existing copy of the same class is
	 * kept. segmentAnim: the montage copy plays this sequence in every segment (the montages of _Sandbox lost theirs when their sequences moved)
	 */
	void RunCopyAsset(FRun& Run, const FJsonObject& Entry)
	{
		const FString From = Entry.GetStringField(TEXT("from"));
		const FString To = Entry.GetStringField(TEXT("to"));
		const FString Name = FPackageName::GetLongPackageAssetName(To);
		UObject* Source = FSoftObjectPath(From).TryLoad();
		if (!Source)
		{
			Run.Error(TEXT("copy: source does not load: ") + From);
			return;
		}
		UObject* Copy = nullptr;
		if (PackageExists(To))
		{
			Copy = FSoftObjectPath(To + TEXT(".") + Name).TryLoad();
			if (!Copy || Copy->GetClass() != Source->GetClass())
			{
				Run.Error(FString::Printf(TEXT("copy: %s exists and is not a %s"), *To, *Source->GetClass()->GetName()));
				return;
			}
			Run.Log(TEXT("same ") + To);
		}
		else
		{
			Run.Log(FString::Printf(TEXT("%s %s (copy of %s)"), Run.bDryRun ? TEXT("would copy") : TEXT("copy"), *To, *From));
			if (Run.bDryRun)
			{
				return;
			}
			Copy = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().DuplicateAsset(Name, FPackageName::GetLongPackagePath(To), Source);
			if (!Copy)
			{
				Run.Error(TEXT("copy failed: ") + To);
				return;
			}
			Run.Created.Add(Copy->GetOutermost()->GetFName());
			Copy->MarkPackageDirty();
			Run.ToSave.AddUnique(Copy->GetOutermost());
		}
		FString SegmentAnim;
		if (Entry.TryGetStringField(TEXT("segmentAnim"), SegmentAnim) && !SegmentAnim.IsEmpty())
		{
			UAnimMontage* Montage = Cast<UAnimMontage>(Copy);
			UAnimSequenceBase* Anim = Cast<UAnimSequenceBase>(FSoftObjectPath(SegmentAnim).TryLoad());
			if (!Montage || !Anim)
			{
				Run.Error(FString::Printf(TEXT("copy: %s is not a montage or %s does not load"), *To, *SegmentAnim));
				return;
			}
			int32 Fixed = 0;
			for (FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
			{
				for (FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
				{
					if (Segment.GetAnimReference() != Anim)
					{
						Montage->Modify();
						// The segment's own timing (start, anim start/end, rate, loops) is kept: only what it plays is set
						Segment.SetAnimReference(Anim, false);
						++Fixed;
					}
				}
			}
			if (Fixed > 0)
			{
				Run.Log(FString::Printf(TEXT("%s: %d segments now play %s"), *To, Fixed, *Anim->GetName()));
				Montage->MarkPackageDirty();
				Run.ToSave.AddUnique(Montage->GetOutermost());
			}
		}
	}

	void RunRebind(FRun& Run, const FJsonObject& Entry)
	{
		const FString AssetPath = Entry.GetStringField(TEXT("asset"));
		const FString Ability = Entry.GetStringField(TEXT("ability"));
		FString Override;
		Entry.TryGetStringField(TEXT("override"), Override);
		const FString MovePath = Entry.GetStringField(TEXT("move"));
		UObject* Asset = FSoftObjectPath(AssetPath).TryLoad();
		TArray<FGSTN_AbilityBinding>* Bindings = nullptr;
		if (UGSTN_PrimaryKitDefinition* Kit = Cast<UGSTN_PrimaryKitDefinition>(Asset))
		{
			Bindings = &Kit->KitBindings;
		}
		else if (UGSTN_WeaponDefinition* Weapon = Cast<UGSTN_WeaponDefinition>(Asset))
		{
			Bindings = &Weapon->Bindings;
		}
		if (!Bindings)
		{
			Run.Error(TEXT("rebind: not a kit or weapon: ") + AssetPath);
			return;
		}
		UGSTN_MoveDefinition* Move = Cast<UGSTN_MoveDefinition>(FSoftObjectPath(MovePath).TryLoad());
		if (!Move && !Run.bDryRun)
		{
			Run.Error(TEXT("rebind: move does not load: ") + MovePath);
			return;
		}
		int32 Changed = 0;
		int32 Already = 0;
		for (FGSTN_AbilityBinding& Binding : *Bindings)
		{
			if (Binding.Move.ToSoftObjectPath() == FSoftObjectPath(MovePath) && Binding.Ability.IsNull() && Binding.TimelineOverride.IsNull())
			{
				++Already;
				continue;
			}
			const bool bMatch = Binding.Move.IsNull() && Binding.Ability.ToSoftObjectPath() == FSoftObjectPath(Ability)
				&& (Override.IsEmpty() ? Binding.TimelineOverride.IsNull() : Binding.TimelineOverride.ToSoftObjectPath() == FSoftObjectPath(Override));
			if (!bMatch)
			{
				continue;
			}
			++Changed;
			Run.Log(FString::Printf(TEXT("%s %s: %s [%s] %s%s -> %s"), Run.bDryRun ? TEXT("would rebind") : TEXT("rebind"), *Asset->GetName(), *Binding.Command.ToString(),
				*Binding.Requirements.RequireTags.ToStringSimple(), *FPackageName::ObjectPathToObjectName(Ability), Override.IsEmpty() ? TEXT("") : *(TEXT(" + ") + FPackageName::ObjectPathToObjectName(Override)),
				*FPackageName::ObjectPathToObjectName(MovePath)));
			if (!Run.bDryRun)
			{
				Asset->Modify();
				// Command, requirements, slot, priority, buffer and membership stay: only what the binding starts changes
				Binding.Move = Move;
				Binding.Ability.Reset();
				Binding.TimelineOverride.Reset();
			}
		}
		if (Changed == 0 && Already == 0)
		{
			Run.Error(FString::Printf(TEXT("rebind: %s has no binding of %s%s"), *Asset->GetName(), *Ability, Override.IsEmpty() ? TEXT("") : *(TEXT(" with ") + Override)));
		}
		if (Changed > 0 && !Run.bDryRun)
		{
			Asset->MarkPackageDirty();
			Run.ToSave.AddUnique(Asset->GetOutermost());
		}
	}

	bool Save(FRun& Run)
	{
		bool bAll = true;
		for (UPackage* Package : Run.ToSave)
		{
			const FString PackageName = Package->GetName();
			if (Run.Protected.Contains(PackageName))
			{
				Run.Error(TEXT("refused to save a protected package: ") + PackageName);
				bAll = false;
				continue;
			}
			const UObject* Asset = Package->FindAssetInPackage();
			if (Cast<UGSTN_CombatTimeline>(Asset) && !Run.Created.Contains(Package->GetFName()))
			{
				Run.Error(TEXT("refused to save an existing timeline: ") + PackageName);
				bAll = false;
				continue;
			}
			const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().FileExists(*Filename))
			{
				// The convention of the content scripts: an asset that existed is backed up before it is written
				const FString Backup = FPaths::ProjectSavedDir() / TEXT("Backups/GAS") / (FPaths::GetCleanFilename(Filename) + TEXT(".bak"));
				IFileManager::Get().Copy(*Backup, *Filename);
			}
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			Args.SaveFlags = SAVE_NoError;
			const bool bSaved = UPackage::SavePackage(Package, nullptr, *Filename, Args);
			Run.Log(FString::Printf(TEXT("%s %s"), bSaved ? TEXT("saved") : TEXT("FAILED to save"), *PackageName));
			bAll &= bSaved;
		}
		return bAll;
	}
}

int32 RunMovePlan(const FString& PlanPath, const FString& OutPath, bool bDryRun)
{
	using namespace GSTNMovePlan;
	FRun Run;
	Run.bDryRun = bDryRun;
	FString Text;
	TSharedPtr<FJsonObject> Plan;
	if (!FFileHelper::LoadFileToString(Text, *PlanPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Plan) || !Plan.IsValid())
	{
		UE_LOG(LogGSTNCombatEditor, Error, TEXT("move plan: cannot read %s"), *PlanPath);
		return 1;
	}
	Run.Log(FString::Printf(TEXT("plan %s%s"), *PlanPath, bDryRun ? TEXT(" (dry run: nothing is saved)") : TEXT("")));
	for (const TSharedPtr<FJsonValue>& Value : Plan->GetArrayField(TEXT("protectedPackages")))
	{
		Run.Protected.Add(Value->AsString());
	}
	const TArray<TSharedPtr<FJsonValue>>* Replaceable = nullptr;
	if (Plan->TryGetArrayField(TEXT("replaceable"), Replaceable))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Replaceable)
		{
			Run.Replaceable.Add(Value->AsString());
		}
	}
	// Assets the moves need (animations brought next to them) first
	const TArray<TSharedPtr<FJsonValue>>* Copies = nullptr;
	if (Plan->TryGetArrayField(TEXT("copyAssets"), Copies))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Copies)
		{
			RunCopyAsset(Run, *Value->AsObject());
		}
	}
	for (const TSharedPtr<FJsonValue>& Value : Plan->GetArrayField(TEXT("moves")))
	{
		RunMove(Run, *Value->AsObject());
	}
	// Bindings only once every move of the plan is made: a kit is never pointed at a move that failed
	if (Run.Errors == 0)
	{
		for (const TSharedPtr<FJsonValue>& Value : Plan->GetArrayField(TEXT("rebind")))
		{
			RunRebind(Run, *Value->AsObject());
		}
	}
	else
	{
		Run.Log(TEXT("bindings left as they are: the plan has errors"));
	}
	if (!bDryRun && Run.Errors == 0)
	{
		Save(Run);
	}
	Run.Log(FString::Printf(TEXT("done: %d errors, %d packages %s"), Run.Errors, Run.ToSave.Num(), bDryRun ? TEXT("would be saved") : TEXT("saved")));
	FFileHelper::SaveStringToFile(FString::Join(Run.Lines, TEXT("\n")) + TEXT("\n"), *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return Run.Errors == 0 ? 0 : 1;
}
