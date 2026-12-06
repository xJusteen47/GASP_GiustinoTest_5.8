// Combat simulation (GAS-NPP fork): the attacker side of the combat tick (combat-m4-hits 6, M4 H8).

#include "Simulation/GSTN_CombatAttacker.h"
#include "Simulation/GSTN_CombatVictim.h"

#include "HAL/IConsoleManager.h"
#include "Hits/GSTN_CombatHitTags.h"
#include "Hits/GSTN_HitRunner.h"
#include "Hits/GSTN_HitShapeUtils.h"
#include "Rules/GSTN_CombatRules.h"
#include "Timeline/GSTN_TimelineTypes.h"
#include "World/GSTN_StepSnapshot.h"

FGameplayTag GSTNHitRelationship::FromIndex(uint8 Index)
{
	switch (Index == 255 ? Index : static_cast<uint8>(Index & ~ForcedBit))
	{
	case 0:
		return GSTNCombatHitTags::Relationship_Self.GetTag();
	case 1:
		return GSTNCombatHitTags::Relationship_Ally.GetTag();
	case 2:
		return GSTNCombatHitTags::Relationship_Enemy.GetTag();
	case 3:
		return GSTNCombatHitTags::Relationship_Neutral.GetTag();
	default:
		return FGameplayTag::EmptyTag;
	}
}

uint8 GSTNHitRelationship::ToIndex(const FGameplayTag& Relationship)
{
	if (Relationship == GSTNCombatHitTags::Relationship_Self.GetTag())
	{
		return 0;
	}
	if (Relationship == GSTNCombatHitTags::Relationship_Ally.GetTag())
	{
		return 1;
	}
	if (Relationship == GSTNCombatHitTags::Relationship_Enemy.GetTag())
	{
		return 2;
	}
	if (Relationship == GSTNCombatHitTags::Relationship_Neutral.GetTag())
	{
		return 3;
	}
	return 255;
}

namespace
{
	/** A hitbox that touches a victim this frame, before the once-per-group and the target limit are applied */
	struct FAttackerCandidate
	{
		int32 EntryIndex = INDEX_NONE;
		int32 HitboxIndex = 0;
		const FGSTN_HitboxSpec* Spec = nullptr;
		FGSTN_HitData Hit;
		FGameplayTag Relationship;
		bool bRelationshipForced = false;
		int32 HurtboxIndex = 0;
		EGSTN_HurtState HurtState = EGSTN_HurtState::Normal;
		FVector HitLocation = FVector::ZeroVector;
		FVector HitboxCenter = FVector::ZeroVector;
		FVector HitboxVelocity = FVector::ZeroVector;
		FVector PreviousHitboxCenter = FVector::ZeroVector;

		/** The shape's local Z in the world (a blade's length), for the case of a hard contact */
		FVector BladeAxis = FVector::UpVector;

		/** The hitbox group of the hitbox (FGSTN_ActiveHitbox::TrackIndex) */
		int32 TrackIndex = INDEX_NONE;

		/** What the target ring stores for this hit: the group, plus the re-hit interval's index for a hitbox that has one (S1) */
		uint8 TargetKey = 0;
	};

	/** The transform that carries a hitbox's keys and shape at a timeline frame; false when its space cannot be placed (a missing baked socket, a projectile) */
	bool BuildCarrier(const FGSTN_HitboxSpec& Spec, const FGSTN_TimelineTrack_Hitbox* Track, const FGSTN_CombatTimelineData& Timeline, const FGSTN_CombatSyncCore& Core, const FTransform& Root,
		int32 TimelineFrame, int32 TrackFrame, FTransform& OutCarrier)
	{
		// A child of its group's transform (parenting, owner 2026-11-16): the keys are relative to the group's offset, and the group's space and socket place it
		const FTransform Key = Track != nullptr
			? UGSTN_HitShapeUtils::EvaluateKeys(Spec.Keys, TrackFrame) * Track->GetParentOffset(Spec)
			: UGSTN_HitShapeUtils::EvaluateKeys(Spec.Keys, TrackFrame);
		const EGSTN_HitboxSpace Space = Track != nullptr ? Track->GetEffectiveSpace(Spec) : Spec.Space;
		const FName SocketName = Track != nullptr ? Track->GetEffectiveSocket(Spec) : Spec.Socket;
		switch (Space)
		{
		case EGSTN_HitboxSpace::Root:
			OutCarrier = Key * Root;
			return true;
		case EGSTN_HitboxSpace::BakedSocket:
		{
			FTransform Socket;
			if (!Timeline.FindBakedSocket(SocketName, TimelineFrame, Socket))
			{
				return false;
			}
			OutCarrier = Key * Socket * Root;
			return true;
		}
		case EGSTN_HitboxSpace::WorldAtMoveStart:
			// A move whose origin was not written (a timeline adopted before the origin existed) falls back to where the attacker is
			OutCarrier = Key * (Core.Hit.MoveOrigin.bSet ? Core.Hit.MoveOrigin.ToTransform() : Root);
			return true;
		case EGSTN_HitboxSpace::Projectile:
		default:
			// Owned by the projectile system, which does not exist yet: the timeline only spawns it
			return false;
		}
	}

	FVector ShapeCenter(const FGSTN_HitShape& Shape, const FTransform& Carrier)
	{
		return (Shape.Local * Carrier).GetLocation();
	}

	/** Case A / case B threshold of the hard-surface slide (plan precisione-weakpoint 1). Read by the simulation: set it the same on every machine */
	TAutoConsoleVariable<float> CVarDeflectFlatAngleDeg(TEXT("gstn.Combat.DeflectFlatAngleDeg"), 35.f,
		TEXT("Angle (deg) between the hit face normal and the blade flat's normal at or below which a ricochet slides along the flat (no recoil); above it the face opposes the blade (recoil after the swing). Useful 30-40."));

	/**
	 * Bends a hitbox carrier along the hard contact face (plan precisione-weakpoint 1). The authored motion of the shape centre, frame by frame
	 * in root space from the contact on, loses its component into the face; the sum of what was removed is the offset of this frame. A frame
	 * whose motion would bend more than MaxDeflectAngleDeg stops the blade: true = the hitbox is closed for the rest of the swing. Pure
	 * function of the timeline, the frame and the quantised contact, so it gives the same path on every machine and in a resimulation
	 */
	bool ApplyDeflection(const FGSTN_HitboxSpec& Spec, const FGSTN_TimelineTrack_Hitbox* Track, int32 TrackIndex, const FGSTN_CombatTimelineData& Timeline, const FGSTN_CombatSyncCore& Core, const FTransform& Root,
		int32 TimelineFrame, int32 TrackFrame, FTransform& InOutCarrier)
	{
		// Only the group that met the face slides, with its own settings; another group open at the same time keeps its authored path
		const FGSTN_HardContactState& Contact = Core.HardContact;
		const EGSTN_HitboxSpace EffectiveSpace = Track != nullptr ? Track->GetEffectiveSpace(Spec) : Spec.Space;
		if (!Contact.IsSet() || TrackIndex != Core.StrikeTrack)
		{
			return false;
		}
		const FGSTN_SweepDeflection& Deflection = *Timeline.ResolveStrike(Core.StrikeTrack).Deflection;
		if (!Deflection.bEnabled || TimelineFrame <= Contact.TimelineFrame
			|| (EffectiveSpace != EGSTN_HitboxSpace::Root && EffectiveSpace != EGSTN_HitboxSpace::BakedSocket))
		{
			return false;
		}
		const FVector Normal = Contact.GetNormal();
		const double MinCos = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(FMath::Clamp(Deflection.MaxDeflectAngleDeg, 0.f, 90.f))));
		const int32 LastFrame = FMath::Min(TimelineFrame, Contact.TimelineFrame + FMath::Max(Deflection.MaxDeflectFrames, 0));
		auto LocalCenter = [&](int32 Frame, FVector& OutCenter)
		{
			FTransform Local;
			if (!BuildCarrier(Spec, Track, Timeline, Core, FTransform::Identity, Frame, FMath::Max(TrackFrame - (TimelineFrame - Frame), 0), Local))
			{
				return false;
			}
			OutCenter = ShapeCenter(Spec.Shape, Local);
			return true;
		};

		FVector Offset = FVector::ZeroVector;
		FVector Previous;
		if (!LocalCenter(Contact.TimelineFrame, Previous))
		{
			return false;
		}
		for (int32 Frame = Contact.TimelineFrame + 1; Frame <= LastFrame; ++Frame)
		{
			FVector Current;
			if (!LocalCenter(Frame, Current))
			{
				return false;
			}
			const FVector Step = Current - Previous;
			Previous = Current;
			const double Into = Step | Normal;
			if (Into >= 0.0)
			{
				continue;
			}
			const double Length = Step.Size();
			const FVector Slide = Step - Normal * Into;
			if (Length > UE_KINDA_SMALL_NUMBER && Slide.Size() / Length < MinCos)
			{
				// Too steep to slide: the blade stops against the face
				return true;
			}
			Offset -= Normal * Into;
		}
		InOutCarrier.AddToTranslation(Root.TransformVectorNoScale(Offset));
		return false;
	}

	/** Stab-only hurtboxes (plan precisione-weakpoint 3): a Stab hitbox group whose hitbox travels into the face within the hurtbox's angle */
	bool PassesStabOnly(bool bStabOnly, float StabMaxAngleDeg, EGSTN_StrikeKind StrikeKind, const FGSTN_HitShape& HurtShape, const FTransform& VictimTransform,
		const FVector& PreviousCenter, const FVector& Center)
	{
		if (!bStabOnly)
		{
			return true;
		}
		const FVector Travel = (Center - PreviousCenter).GetSafeNormal();
		if (StrikeKind != EGSTN_StrikeKind::Stab || Travel.IsZero())
		{
			return false;
		}
		const FVector Normal = UGSTN_HitShapeUtils::OutwardNormal(HurtShape, VictimTransform, PreviousCenter, -Travel);
		return (Travel | -Normal) >= FMath::Cos(FMath::DegreesToRadians(static_cast<double>(FMath::Clamp(StabMaxAngleDeg, 0.f, 90.f)))) - UE_KINDA_SMALL_NUMBER;
	}

	int32 CountTargetsOfGroup(const FGSTN_HitSyncState& Hit, int32 TimelineStartFrame, uint8 HitGroup)
	{
		int32 Count = 0;
		for (int32 Age = 0; Age < Hit.NumHitTargets(); ++Age)
		{
			const FGSTN_HitTarget& Target = Hit.GetHitTarget(Age);
			Count += Target.TimelineStartFrame == TimelineStartFrame && Target.HitGroup == HitGroup ? 1 : 0;
		}
		return Count;
	}
}

void FGSTN_CombatAttacker::Tick(const FGSTN_AttackerTickInput& In, FGSTN_CombatSyncCore& Core, FGSTN_TimelineFrameResult& Scratch, TArray<FGSTN_AttackerHit>& OutHits)
{
	OutHits.Reset();
	if (!In.Timeline || !In.Snapshot || In.AttackerId == INDEX_NONE || Core.ActionState != EGSTN_ActionState::InTimeline || Core.TimelineStartFrame == INDEX_NONE)
	{
		return;
	}

	FGSTN_TimelinePlayer::EvaluateHits(*In.Timeline, In.TimelineFrame, Scratch);
	if (Scratch.Hitboxes.IsEmpty())
	{
		return;
	}

	const FGSTN_StepSnapshot& Snapshot = *In.Snapshot;
	const int32 StartFrame = Core.TimelineStartFrame;
	const FVector AttackerFacing = In.Root.GetUnitAxis(EAxis::X);

	// 1 to 4: every open hitbox against every candidate. A victim is hit once per group and execution; several hitboxes of one group that
	// touch the same victim in the same frame leave the one with the highest Data.Priority (ties: the lower index)
	TArray<FAttackerCandidate, TInlineAllocator<8>> Candidates;
	TArray<int32> EntryIndices;
	TArray<int32, TInlineAllocator<8>> Overlapped;

	for (int32 HitboxIndex = 0; HitboxIndex < Scratch.Hitboxes.Num(); ++HitboxIndex)
	{
		const FGSTN_ActiveHitbox& Active = Scratch.Hitboxes[HitboxIndex];
		if (!Active.Spec || In.GroupMask.Has(Active.Spec->HitGroup))
		{
			continue;
		}
		const FGSTN_HitboxSpec& Spec = *Active.Spec;
		// The strike settings of this hitbox's group (its own or the move's): what stab-only hurtboxes test
		const FGSTN_StrikeSettings ActiveStrike = In.Timeline->ResolveStrike(Active.TrackIndex);

		FTransform Carrier;
		if (!BuildCarrier(Spec, Active.Track, *In.Timeline, Core, In.Root, In.TimelineFrame, Active.TrackFrame, Carrier))
		{
			continue;
		}
		// The previous carrier moves the keys and the baked frame back one frame and keeps the root: the root of the previous frame is not state
		FTransform PreviousCarrier = Carrier;
		if (!BuildCarrier(Spec, Active.Track, *In.Timeline, Core, In.Root, FMath::Max(In.TimelineFrame - 1, 0), FMath::Max(Active.TrackFrame - 1, 0), PreviousCarrier))
		{
			PreviousCarrier = Carrier;
		}
		// The slide along a hard face; a blade the face stopped has no hitbox left
		if (ApplyDeflection(Spec, Active.Track, Active.TrackIndex, *In.Timeline, Core, In.Root, In.TimelineFrame, Active.TrackFrame, Carrier))
		{
			continue;
		}
		ApplyDeflection(Spec, Active.Track, Active.TrackIndex, *In.Timeline, Core, In.Root, FMath::Max(In.TimelineFrame - 1, 0), FMath::Max(Active.TrackFrame - 1, 0), PreviousCarrier);

		if (In.DebugShapes)
		{
			FGSTN_AttackerDebugShape& Debug = In.DebugShapes->AddDefaulted_GetRef();
			Debug.Frame = In.Frame;
			Debug.HitboxIndex = HitboxIndex;
			Debug.Space = static_cast<uint8>(Active.Track != nullptr ? Active.Track->GetEffectiveSpace(Spec) : Spec.Space);
			Debug.Shape = Spec.Shape;
			Debug.World = Carrier;
		}

		const FVector HitboxCenter = ShapeCenter(Spec.Shape, Carrier);
		const FVector HitboxVelocity = (HitboxCenter - ShapeCenter(Spec.Shape, PreviousCarrier)) / FMath::Max<double>(In.StepSeconds, UE_SMALL_NUMBER);

		// 2: broadphase. The box holds the shape at the current and the previous carrier, grown by its largest world extent, the offset of the
		// shape inside its carrier and the largest scale a relationship variant gives it
		double VariantScale = 1.0;
		for (const TPair<FGameplayTag, FGSTN_HitVariant>& Pair : Spec.RelationshipVariants)
		{
			VariantScale = FMath::Max<double>(VariantScale, Pair.Value.ShapeScale);
		}
		const double Reach = (Spec.Shape.Extent.GetMax() * FMath::Max(Carrier.GetScale3D().GetAbsMax(), PreviousCarrier.GetScale3D().GetAbsMax())
			+ Spec.Shape.Local.GetLocation().Size()) * VariantScale;
		FBox Bounds(ForceInit);
		Bounds += HitboxCenter;
		Bounds += ShapeCenter(Spec.Shape, PreviousCarrier);
		Bounds = Bounds.ExpandBy(Reach);
		EntryIndices.Reset();
		Snapshot.QueryCandidates(Bounds, EntryIndices);

		for (const int32 EntryIndex : EntryIndices)
		{
			const FGSTN_SnapshotEntry& Victim = Snapshot.Entries[EntryIndex];
			// Hurtboxes sit on the victim's standing combat root (owner 2026-11-30), never on its capsule centre
			const FTransform VictimRoot = Victim.GetCombatRoot();
			if (!Victim.Hurtboxes || Victim.Hurtboxes->Hurtboxes.IsEmpty())
			{
				continue;
			}

			// 3: relationship, then what the rules let through, then the hitbox's variant
			FGSTN_RelationshipQuery Query;
			Query.AttackerEntityId = In.AttackerId;
			Query.AttackerTeamId = In.AttackerTeam.GetId();
			Query.VictimEntityId = Victim.EntityId;
			Query.VictimTeamId = Victim.Team.GetId();
			const FGameplayTag Relationship = In.Rules ? In.Rules->ResolveRelationship(Query) : UGSTN_RelationshipResolver::DefaultRule(Query);

			const FGSTN_HitVariant* Variant = Spec.RelationshipVariants.Find(Relationship);
			if (Variant && Variant->bIgnore)
			{
				continue;
			}
			if (Relationship == GSTNCombatHitTags::Relationship_Self.GetTag())
			{
				// Self is never hit unless the hitbox says what to do about it
				if (!Variant)
				{
					continue;
				}
			}
			else if (!(Variant && Variant->bForceHittable) && (In.Rules ? !In.Rules->IsRelationshipHittable(Relationship)
				: (Relationship != GSTNCombatHitTags::Relationship_Enemy.GetTag() && Relationship != GSTNCombatHitTags::Relationship_Neutral.GetTag())))
			{
				continue;
			}
			// The group's key; a re-hit interval (S1) makes each interval a key of its own. Without one it is the group, as before
			const uint8 TargetKey = Spec.MakeTargetKey(In.Frame - StartFrame);
			if (Core.Hit.HasHitTarget(Victim.EntityId, StartFrame, TargetKey))
			{
				continue;
			}

			// 4: overlap against the hurtboxes the victim's modifiers leave hittable
			const FGSTN_HitShape HitShape = Variant && !FMath::IsNearlyEqual(Variant->ShapeScale, 1.f) ? UGSTN_HitShapeUtils::ScaleShape(Spec.Shape, Variant->ShapeScale) : Spec.Shape;
			const TArray<FGSTN_Hurtbox>& Hurtboxes = Victim.Hurtboxes->Hurtboxes;
			// The hard hurtbox this group already met is behind the blade: it slides on it, it does not hit it again (another group may ricochet on it)
			const int32 HardHurtbox = Core.HardContact.IsSet() && Core.HardContact.VictimId == Victim.EntityId && Core.StrikeTrack == Active.TrackIndex ? Core.HardContact.Hurtbox : INDEX_NONE;
			const FVector PreviousCenter = ShapeCenter(Spec.Shape, PreviousCarrier);
			Overlapped.Reset();
			for (int32 HurtIndex = 0; HurtIndex < Hurtboxes.Num(); ++HurtIndex)
			{
				if (HurtIndex == HardHurtbox || (Victim.HurtStates.IsValidIndex(HurtIndex) && Victim.HurtStates[HurtIndex].State == EGSTN_HurtState::Intangible))
				{
					continue;
				}
				// The posed shape (bones, detail level: owner 2026-11-16); a hurtbox the level leaves out is reached only through its extensions below
				if (!Victim.IsHurtboxPresent(HurtIndex))
				{
					continue;
				}
				const FGSTN_HitShape& HurtShape = Victim.GetHurtShape(HurtIndex);
				if (!PassesStabOnly(Hurtboxes[HurtIndex].bStabOnly, Hurtboxes[HurtIndex].StabMaxAngleDeg, ActiveStrike.Kind, HurtShape, VictimRoot, PreviousCenter, HitboxCenter))
				{
					continue;
				}
				const bool bTouches = Spec.bSweepBetweenFrames
					? UGSTN_HitShapeUtils::SweptOverlap(HitShape, PreviousCarrier, Carrier, HurtShape, VictimRoot)
					: UGSTN_HitShapeUtils::Overlap(HitShape, Carrier, HurtShape, VictimRoot);
				// A hurtbox with an opening (a cavity behind armour, combat-m4-hits 9c B) counts only through its mouth and for a hitbox that
				// fits; otherwise it stays out of the list and the pick below falls to the armour by Priority. No opening: one bool
				if (bTouches && (!Hurtboxes[HurtIndex].Opening.bEnabled || UGSTN_HitShapeUtils::PassesOpening(Hurtboxes[HurtIndex].Opening, HitShape, PreviousCarrier, Carrier, Spec.bSweepBetweenFrames, VictimRoot)))
				{
					Overlapped.Add(HurtIndex);
				}
			}
			// The pose extensions (a move's Hurtbox track, a kit's movement body) count as the set hurtbox they name: its state, its stab rule. No opening:
			// an extension is outside the armour by construction
			Victim.AppendExtensionOverlaps(Overlapped,
				[&](const FGSTN_HitShape& Shape)
				{
					return Spec.bSweepBetweenFrames
						? UGSTN_HitShapeUtils::SweptOverlap(HitShape, PreviousCarrier, Carrier, Shape, VictimRoot)
						: UGSTN_HitShapeUtils::Overlap(HitShape, Carrier, Shape, VictimRoot);
				},
				[&](int32 HurtIndex)
				{
					return HurtIndex == HardHurtbox || (Victim.HurtStates.IsValidIndex(HurtIndex) && Victim.HurtStates[HurtIndex].State == EGSTN_HurtState::Intangible)
						|| Hurtboxes[HurtIndex].bStabOnly;
				});
			// The extras of the snapshot (a shield bubble) are tested like the body; they have no hurt state, so nothing makes them intangible.
			// An outside-only shell (the backpack dome) is not there for an attacker whose root of the end of the previous frame is inside it
			for (int32 ExtraPosition = 0; ExtraPosition < Victim.ExtraHurtboxes.Num(); ++ExtraPosition)
			{
				const FGSTN_ExtraHurtbox& Extra = Victim.ExtraHurtboxes[ExtraPosition];
				const FGSTN_HitShape& ExtraShape = Extra.Shape;
				if (GSTNHurtboxIndex::FromExtraPosition(ExtraPosition) == HardHurtbox || Extra.IsSkippedFrom(In.Root.GetLocation(), VictimRoot)
					|| !PassesStabOnly(Extra.bStabOnly, Extra.StabMaxAngleDeg, ActiveStrike.Kind, ExtraShape, VictimRoot, PreviousCenter, HitboxCenter))
				{
					continue;
				}
				const bool bTouches = Spec.bSweepBetweenFrames
					? UGSTN_HitShapeUtils::SweptOverlap(HitShape, PreviousCarrier, Carrier, ExtraShape, VictimRoot)
					: UGSTN_HitShapeUtils::Overlap(HitShape, Carrier, ExtraShape, VictimRoot);
				if (bTouches)
				{
					Overlapped.Add(GSTNHurtboxIndex::FromExtraPosition(ExtraPosition));
				}
			}
			if (Overlapped.IsEmpty())
			{
				continue;
			}
			// The hit with the variant applied: its type decides which extras let it through, so it is resolved before the pick
			const FGSTN_HitData VariantHit = Variant ? UGSTN_HitDataUtils::ApplyVariant(Spec.Data, *Variant) : Spec.Data;
			const int32 Picked = UGSTN_HitShapeUtils::PickHurtboxIndex(Overlapped, Hurtboxes, Victim.ExtraHurtboxes, VariantHit.HitType);
			const FGSTN_HitShape* PickedShape = Victim.FindHurtboxShape(Picked);
			if (Picked == INDEX_NONE || !PickedShape)
			{
				continue;
			}

			FAttackerCandidate Candidate;
			Candidate.EntryIndex = EntryIndex;
			Candidate.HitboxIndex = HitboxIndex;
			Candidate.Spec = &Spec;
			Candidate.Hit = VariantHit;
			// A charged move (Charge Hold): Smash's charge scales the damage only; the knockback grows with it through the formula
			Candidate.Hit.Damage *= In.DamageScale;
			Candidate.Relationship = Relationship;
			Candidate.bRelationshipForced = Variant && Variant->bForceHittable;
			Candidate.HurtboxIndex = Picked;
			Candidate.HurtState = Victim.HurtStates.IsValidIndex(Picked) ? Victim.HurtStates[Picked].State : EGSTN_HurtState::Normal;
			Candidate.HitboxCenter = HitboxCenter;
			Candidate.HitLocation = (HitboxCenter + ShapeCenter(*PickedShape, VictimRoot)) * 0.5;
			Candidate.HitboxVelocity = HitboxVelocity;
			Candidate.PreviousHitboxCenter = PreviousCenter;
			Candidate.BladeAxis = (Spec.Shape.Local * Carrier).GetRotation().GetAxisZ();
			Candidate.TrackIndex = Active.TrackIndex;
			Candidate.TargetKey = TargetKey;

			bool bReplaced = false;
			for (FAttackerCandidate& Existing : Candidates)
			{
				if (Existing.EntryIndex == EntryIndex && Existing.Spec->HitGroup == Spec.HitGroup)
				{
					if (Candidate.Hit.Priority > Existing.Hit.Priority)
					{
						Existing = Candidate;
					}
					bReplaced = true;
					break;
				}
			}
			if (!bReplaced)
			{
				Candidates.Add(Candidate);
			}
		}
	}

	if (Candidates.IsEmpty())
	{
		return;
	}

	// Victims by id, hitboxes by index: the order every machine writes the ring and the inbox in
	Candidates.Sort([](const FAttackerCandidate& A, const FAttackerCandidate& B)
	{
		return A.EntryIndex != B.EntryIndex ? A.EntryIndex < B.EntryIndex : A.HitboxIndex < B.HitboxIndex;
	});

	// 5 and 6: the new hits and what the attacker does about each
	int32 LongestHitstop = 0;
	float MeterTotal = 0.f;
	for (const FAttackerCandidate& Candidate : Candidates)
	{
		const FGSTN_SnapshotEntry& Victim = Snapshot.Entries[Candidate.EntryIndex];
		const FTransform VictimRoot = Victim.GetCombatRoot();
		const uint8 Group = Candidate.Spec->HitGroup;
		// MaxTargetsPerGroup counts per key: per interval for a re-hit hitbox, per attack otherwise
		if (CountTargetsOfGroup(Core.Hit, StartFrame, Candidate.TargetKey) >=FMath::Clamp<int32>(Candidate.Spec->MaxTargetsPerGroup, 1, FGSTN_HitSyncState::MaxHitTargets))
		{
			continue;
		}

		FGSTN_HitResolutionContext Context;
		FGSTN_ResolvedHit& Incoming = Context.Incoming;
		Incoming.Hit = Candidate.Hit;
		Incoming.AttackerEntityId = In.AttackerId;
		Incoming.AttackerTeamId = In.AttackerTeam.GetId();
		FGSTN_CombatVictim::SetAttackerExtensions(Incoming, Snapshot.Find(In.AttackerId));
		// The TeamFilter step refuses Self, and the hitbox's Self variant already decided this hit may happen: the prediction runs it as an
		// ordinary enemy hit. The inbox entry keeps the real relationship
		Incoming.Relationship = Candidate.Relationship == GSTNCombatHitTags::Relationship_Self.GetTag() ? GSTNCombatHitTags::Relationship_Enemy.GetTag() : Candidate.Relationship;
		Incoming.bRelationshipForced = Candidate.bRelationshipForced;
		Incoming.Up = In.Up;
		Incoming.AttackerFacing = AttackerFacing;
		Incoming.Frame = In.Frame;
		const FGSTN_HitShape* VictimShape = Victim.FindHurtboxShape(Candidate.HurtboxIndex);
		const FVector VictimCenter = VictimShape ? ShapeCenter(*VictimShape, VictimRoot) : VictimRoot.GetLocation();
		Incoming.HitboxToVictim = (VictimCenter - Candidate.HitboxCenter).GetSafeNormal(UE_SMALL_NUMBER, AttackerFacing);
		Incoming.HitboxVelocity = Candidate.HitboxVelocity;
		// The snapshot does not say whether the victim stands on something; only a Sakurai angle reads it, and the authority recomputes it
		Incoming.bVictimGrounded = false;

		Context.Victim = FGSTN_CombatVictim::MakeVictimView(Victim, In.Rules);

		Context.HurtboxIndex = static_cast<uint8>(Candidate.HurtboxIndex);
		Context.HurtState = Candidate.HurtState;
		if (Victim.HurtStates.IsValidIndex(Candidate.HurtboxIndex))
		{
			Context.ArmorThreshold = Victim.HurtStates[Candidate.HurtboxIndex].ArmorThreshold;
		}
		Context.HurtboxSet = Victim.Hurtboxes;
		if (In.Rules)
		{
			FGSTN_HitPipelineRunner::Run(*In.Rules, Context);
		}
		if (!Context.Outcome.bHit)
		{
			// A step of the rules refused the hit after all: it did not happen
			continue;
		}

		FGSTN_AttackerHit& Hit = OutHits.AddDefaulted_GetRef();
		Hit.VictimId = Victim.EntityId;
		Hit.HitGroup = Group;
		Hit.TargetKey = Candidate.TargetKey;
		Hit.bHasKnockback = Context.Outcome.bHasKnockback;
		Hit.bBlocked = Context.Outcome.bBlocked;
		Hit.bParried = Context.Outcome.bParried;
		Hit.bClank = Context.Outcome.bClank;
		Hit.Knockback = Context.Outcome.Knockback;
		Hit.CueTag = Candidate.Hit.CueTag;
		Hit.HitLocation = Candidate.HitLocation;

		FGSTN_HitContextView ContextView;
		FGSTN_HitPipelineRunner::MakeView(In.Rules, Context, ContextView);
		Hit.bRicochet = FGSTN_AttackerOutcomeRegistry::Get().Evaluate(In.Rules, ContextView) == EGSTN_AttackerHitOutcome::Ricochet;

		// FinishThenRecoil (plan precisione-weakpoint 1-2): the first hard contact of the swing is remembered instead of ending it. The victim
		// stays out of the target ring so a soft hurtbox or weak point of it met during the slide is still a normal hit
		bool bStartsHardContact = false;
		Hit.TrackIndex = Candidate.TrackIndex;
		if (Hit.bRicochet && !Core.HardContact.IsSet() && In.Timeline->ResolveStrike(Candidate.TrackIndex).Behaviour == EGSTN_HardSurfaceBehaviour::FinishThenRecoil)
		{
			bStartsHardContact = true;
			Core.StrikeTrack = static_cast<int16>(Candidate.TrackIndex);
			const FVector Travel = Candidate.HitboxVelocity.GetSafeNormal(UE_SMALL_NUMBER, AttackerFacing);
			const FVector WorldNormal = VictimShape ? UGSTN_HitShapeUtils::OutwardNormal(*VictimShape, VictimRoot, Candidate.PreviousHitboxCenter, -Travel) : -Travel;
			FGSTN_HardContactState& Contact = Core.HardContact;
			Contact.VictimId = Victim.EntityId;
			Contact.TimelineFrame = In.TimelineFrame;
			Contact.Hurtbox = static_cast<uint8>(Candidate.HurtboxIndex);
			Contact.SetNormal(In.Root.InverseTransformVectorNoScale(WorldNormal));
			// The case from the quantised normal, which every later tick uses too. The flat's normal is blade x travel; none (a blade moving
			// along itself) is a face that opposes it
			const FVector FlatNormal = (Candidate.BladeAxis ^ Travel).GetSafeNormal();
			const FVector QuantisedNormal = In.Root.TransformVectorNoScale(Contact.GetNormal());
			const double CosThreshold = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(FMath::Clamp(CVarDeflectFlatAngleDeg.GetValueOnAnyThread(), 0.f, 90.f))));
			Contact.bOpposed = FlatNormal.IsZero() || FMath::Abs(QuantisedNormal | FlatNormal) < CosThreshold;
			Contact.bRecoilPending = Contact.bOpposed;
		}
		if (!bStartsHardContact)
		{
			Hit.bReplacedTarget = Core.Hit.AddHitTarget(Victim.EntityId, StartFrame, Candidate.TargetKey);
		}

		if (!Hit.bRicochet)
		{
			// The consequences the attacker predicts: the hit is confirmed (the gate of OnHit cancels) and its own hitstop opens. A parried hit
			// confirms nothing (M6 F7: the punish follows; OnBlock stays false, a blocked hit confirms like a hit)
			if (!Context.Outcome.bParried)
			{
				Core.Hit.HitConfirmFlags |= GetConfirmBit(Group);
			}
			if (Context.Outcome.bHasKnockback)
			{
				Hit.AttackerHitstopFrames = FMath::Max(Context.Outcome.Knockback.AttackerHitstopFrames, 0);
				LongestHitstop = FMath::Max(LongestHitstop, Hit.AttackerHitstopFrames);
			}
			for (const FGSTN_HitRequest& Request : Context.Outcome.Requests)
			{
				if (Request.Kind == EGSTN_HitRequestKind::MeterGain && Request.Target == EGSTN_HitRequestTarget::Attacker)
				{
					Hit.MeterGain += Request.Magnitude;
				}
			}
			MeterTotal += Hit.MeterGain;
		}

		FGSTN_HitInboxEntry& Entry = Hit.Entry;
		Entry.Frame = In.Frame;
		Entry.AttackerId = In.AttackerId;
		Entry.AttackerTeam = In.AttackerTeam.GetId();
		Entry.Hit = Candidate.Hit;
		Entry.HitLocation = Candidate.HitLocation;
		Entry.HitboxVelocity = Candidate.HitboxVelocity;
		Entry.AttackerYaw = static_cast<float>(AttackerFacing.Rotation().Yaw);
		Entry.Relationship = GSTNHitRelationship::ToIndex(Candidate.Relationship);
		if (Candidate.bRelationshipForced && Entry.Relationship != 255)
		{
			Entry.Relationship |= GSTNHitRelationship::ForcedBit;
		}
		Entry.HurtboxIndex = static_cast<uint8>(Candidate.HurtboxIndex);
		Entry.AttackerHitboxIndex = static_cast<uint8>(FMath::Min(Candidate.HitboxIndex, 255));
		Entry.HurtState = static_cast<uint8>(Candidate.HurtState);
		Entry.bRicochet = Hit.bRicochet;
	}

	if (LongestHitstop > 0)
	{
		// Same window the debug button opened: the frame of the hit runs on, the next ones stand still, and the Mover half is a freeze request
		Core.HitstopStartFrame = In.Frame;
		Core.HitstopEndFrame = In.Frame + LongestHitstop;
		Core.Requests.Add(EGSTN_RequestType::Freeze, In.Frame, static_cast<int16>(FMath::Min(LongestHitstop, 32767)));
	}
	if (MeterTotal > 0.f)
	{
		Core.Requests.Add(EGSTN_RequestType::MeterGain, In.Frame, static_cast<int16>(FMath::Clamp(FMath::RoundToInt(MeterTotal), 1, 32767)));
	}
}

void FGSTN_CombatAttacker::CollectHitboxShapes(const FGSTN_CombatTimelineData& Timeline, int32 TimelineFrame, const FGSTN_CombatSyncCore& Core,
	const FTransform& Root, FGSTN_TimelineFrameResult& Scratch, TArray<FGSTN_AttackerDebugShape>& OutShapes)
{
	OutShapes.Reset();
	if (TimelineFrame < 0)
	{
		return;
	}
	FGSTN_TimelinePlayer::EvaluateHits(Timeline, TimelineFrame, Scratch);
	for (int32 HitboxIndex = 0; HitboxIndex < Scratch.Hitboxes.Num(); ++HitboxIndex)
	{
		const FGSTN_ActiveHitbox& Active = Scratch.Hitboxes[HitboxIndex];
		if (!Active.Spec)
		{
			continue;
		}
		const FGSTN_HitboxSpec& Spec = *Active.Spec;
		// The same carrier and slide as the step (Tick), so the drawn blade is the one that hits
		FTransform Carrier;
		if (!BuildCarrier(Spec, Active.Track, Timeline, Core, Root, TimelineFrame, Active.TrackFrame, Carrier))
		{
			continue;
		}
		if (ApplyDeflection(Spec, Active.Track, Active.TrackIndex, Timeline, Core, Root, TimelineFrame, Active.TrackFrame, Carrier))
		{
			continue;
		}
		FGSTN_AttackerDebugShape& Shape = OutShapes.AddDefaulted_GetRef();
		Shape.Frame = TimelineFrame;
		Shape.HitboxIndex = HitboxIndex;
		Shape.Space = static_cast<uint8>(Active.Track != nullptr ? Active.Track->GetEffectiveSpace(Spec) : Spec.Space);
		Shape.Shape = Spec.Shape;
		Shape.World = Carrier;
		Shape.TrackIndex = Active.TrackIndex;
	}
}

void FGSTN_CombatAttacker::CollectSwingTipShapes(const FGSTN_CombatTimelineData& Timeline, int32 TimelineFrame, const FGSTN_CombatSyncCore& Core,
	const FTransform& Root, int32 LeadInFrames, int32 FollowThroughFrames, FGSTN_TimelineFrameResult& Scratch, TArray<FGSTN_AttackerDebugShape>& OutShapes)
{
	OutShapes.Reset();
	if (TimelineFrame < 0)
	{
		return;
	}
	FGSTN_TimelinePlayer::EvaluateHits(Timeline, TimelineFrame, Scratch);
	if (!Scratch.Hitboxes.IsEmpty())
	{
		return;
	}
	// The socket hitboxes of Frame, placed on the socket of TimelineFrame; true when any was found
	auto CollectAt = [&](int32 Frame) -> bool
	{
		FGSTN_TimelinePlayer::EvaluateHits(Timeline, Frame, Scratch);
		for (int32 HitboxIndex = 0; HitboxIndex < Scratch.Hitboxes.Num(); ++HitboxIndex)
		{
			const FGSTN_ActiveHitbox& Active = Scratch.Hitboxes[HitboxIndex];
			if (!Active.Spec)
			{
				continue;
			}
			const FGSTN_HitboxSpec& Spec = *Active.Spec;
			const EGSTN_HitboxSpace Space = Active.Track != nullptr ? Active.Track->GetEffectiveSpace(Spec) : Spec.Space;
			FTransform Carrier;
			if (Space != EGSTN_HitboxSpace::BakedSocket || !BuildCarrier(Spec, Active.Track, Timeline, Core, Root, TimelineFrame, Active.TrackFrame, Carrier))
			{
				continue;
			}
			FGSTN_AttackerDebugShape& Shape = OutShapes.AddDefaulted_GetRef();
			Shape.Frame = TimelineFrame;
			Shape.HitboxIndex = HitboxIndex;
			Shape.Space = static_cast<uint8>(Space);
			Shape.Shape = Spec.Shape;
			Shape.World = Carrier;
			Shape.TrackIndex = Active.TrackIndex;
		}
		return !OutShapes.IsEmpty();
	};
	for (int32 Ahead = 1; Ahead <= LeadInFrames; ++Ahead)
	{
		if (CollectAt(TimelineFrame + Ahead))
		{
			return;
		}
	}
	for (int32 Back = 1; Back <= FollowThroughFrames && TimelineFrame - Back >= 0; ++Back)
	{
		if (CollectAt(TimelineFrame - Back))
		{
			return;
		}
	}
}
