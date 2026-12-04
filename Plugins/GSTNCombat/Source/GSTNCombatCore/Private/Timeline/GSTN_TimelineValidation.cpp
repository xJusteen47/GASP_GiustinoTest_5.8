#include "Timeline/GSTN_TimelineValidation.h"
#include "Hits/GSTN_HitReachUtils.h"
#include "Animation/AnimMontage.h"
#include "Rules/GSTN_CombatRulesValidation.h"
#include "Timeline/GSTN_AirMomentumTrack.h"

namespace
{
	void Add(TArray<FGSTN_TimelineMessage>& Out, bool bError, FString&& Text)
	{
		FGSTN_TimelineMessage& Message = Out.AddDefaulted_GetRef();
		Message.bError = bError;
		Message.Text = MoveTemp(Text);
	}

	/**
	 * bRequired: a HurtboxModifier with no selector modifies nothing, an error. A Hitbox track's Part is a label (the outline shows it; no hit
	 * code reads it, hitboxes are placed by Space and Socket), so an empty one is fine there: only a name that does not exist is reported
	 */
	void CheckSelector(const TCHAR* Kind, int32 Index, const FGSTN_PartSelector& Part, const FGSTN_TimelineValidationContext& Context, TArray<FGSTN_TimelineMessage>& Out,
		bool bRequired = true)
	{
		if (Part.IsEmpty() && !bRequired)
		{
			return;
		}
		if (Part.IsEmpty())
		{
			Add(Out, true, FString::Printf(TEXT("Track %d (%s) addresses no part, group or tag. A whole-body target is spelled with the group that holds every part."), Index, Kind));
			return;
		}
		if (Context.KnownPartNames && !Part.PartName.IsNone() && !Context.KnownPartNames->Contains(Part.PartName))
		{
			Add(Out, true, FString::Printf(TEXT("Track %d (%s): unknown part '%s'."), Index, Kind, *Part.PartName.ToString()));
		}
		if (Context.KnownGroupNames && !Part.GroupName.IsNone() && !Context.KnownGroupNames->Contains(Part.GroupName))
		{
			Add(Out, true, FString::Printf(TEXT("Track %d (%s): unknown group '%s'."), Index, Kind, *Part.GroupName.ToString()));
		}
	}

	bool HasValidExtent(const FGSTN_HitShape& Shape)
	{
		switch (Shape.Type)
		{
		case EGSTN_ShapeType::Sphere:
			return Shape.Extent.X > 0.0;
		case EGSTN_ShapeType::Capsule:
			return Shape.Extent.X > 0.0 && Shape.Extent.Z >= Shape.Extent.X;
		case EGSTN_ShapeType::Box:
			return Shape.Extent.X > 0.0 && Shape.Extent.Y > 0.0 && Shape.Extent.Z > 0.0;
		}
		return false;
	}

	void CheckHitData(const TCHAR* Where, int32 Index, int32 HitboxIndex, const FGSTN_HitData& Hit, TArray<FGSTN_TimelineMessage>& Out)
	{
		// The limit of a hitstop override is the tuning of the model the match plays; the data cannot see it, so the default tuning stands for it
		// (the standard model): an override above it is clamped there too, and the designer should know before the playtest
		TArray<FGSTN_ReactionMessage> HitstopMessages;
		FGSTN_CombatRulesValidation::ValidateHitstopOverride(Hit, FGSTN_ReactionTuning(), HitstopMessages);
		for (const FGSTN_ReactionMessage& HitstopMessage : HitstopMessages)
		{
			Add(Out, HitstopMessage.bError, FString::Printf(TEXT("Track %d, hitbox %d (%s): %s"), Index, HitboxIndex, Where, *HitstopMessage.Text));
		}

		// Only Normal hits have a pipeline path in M4: the other types are carried as data (plan assumption M4.13)
		if (!Hit.IsNormalHitType())
		{
			Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d (%s): HitType %s is data only in M4 and behaves as Normal."), Index, HitboxIndex, Where, *Hit.HitType.ToString()));
		}
	}

	/** Reach data (M11 L4): a reach axis that can never move the shape, or one on a projectile, is a mod that silently does nothing */
	void CheckReach(int32 Index, int32 HitboxIndex, const FGSTN_HitboxSpec& Spec, TArray<FGSTN_TimelineMessage>& Out)
	{
		if (Spec.ReachAxis == EGSTN_ReachAxis::None)
		{
			return;
		}
		if (Spec.Space == EGSTN_HitboxSpace::Projectile)
		{
			Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d: a projectile hitbox ignores its ReachAxis (the projectile owns its shape)."), Index, HitboxIndex));
			return;
		}
		const FVector Axis = UGSTN_HitReachUtils::AxisVector(Spec.ReachAxis);
		bool bMoves = false;
		const int32 Count = FMath::Max(Spec.Keys.Num(), 1);
		for (int32 KeyIndex = 0; KeyIndex < Count && !bMoves; ++KeyIndex)
		{
			const FVector Centre = UGSTN_HitReachUtils::GetCentreInSpace(Spec, Spec.Keys.IsEmpty() ? INDEX_NONE : KeyIndex);
			bMoves = FMath::Abs(FVector::DotProduct(Centre, Axis)) > UE_KINDA_SMALL_NUMBER;
		}
		if (!bMoves && !Spec.bScaleExtentWithReach)
		{
			Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d: the reach axis cannot change this hitbox (its centre sits on the space origin along the axis and the extent is kept). Author it from the grip, along the blade."), Index, HitboxIndex));
		}
	}

	/** Sweet and sour spots of one group must stretch together, or a longer blade leaves the sweetspot behind (combat-loadout-mods 8) */
	void CheckReachGroups(int32 Index, const FGSTN_TimelineTrack_Hitbox& Track, TArray<FGSTN_TimelineMessage>& Out)
	{
		TMap<uint8, TPair<bool, bool>> Groups; // Group -> (some scale with reach, some do not)
		for (const FGSTN_HitboxSpec& Spec : Track.Hitboxes)
		{
			TPair<bool, bool>& Seen = Groups.FindOrAdd(Spec.HitGroup, TPair<bool, bool>(false, false));
			(UGSTN_HitReachUtils::IsReachScalable(Spec) ? Seen.Key : Seen.Value) = true;
		}
		for (const TPair<uint8, TPair<bool, bool>>& Group : Groups)
		{
			if (Group.Value.Key && Group.Value.Value)
			{
				Add(Out, false, FString::Printf(TEXT("Track %d, group %d: some hitboxes have a ReachAxis and some do not, so a reach mod moves only part of the group (a sweetspot left behind the new tip)."), Index, Group.Key));
			}
		}
	}

	void CheckHitboxes(int32 Index, const FGSTN_TimelineTrack_Hitbox& Track, const FGSTN_CombatTimelineData& Data, TArray<FGSTN_TimelineMessage>& Out)
	{
		// Parenting (owner 2026-11-16): a group transform in the projectile space places nothing
		if (Track.bUseGroupTransform && Track.GroupSpace == EGSTN_HitboxSpace::Projectile)
		{
			Add(Out, true, FString::Printf(TEXT("Track %d: the group transform cannot be in the Projectile space (use Root, BakedSocket or WorldAtMoveStart)."), Index));
		}
		for (int32 HitboxIndex = 0; HitboxIndex < Track.Hitboxes.Num(); ++HitboxIndex)
		{
			const FGSTN_HitboxSpec& Spec = Track.Hitboxes[HitboxIndex];
			// The space and socket the hitbox is placed in after parenting
			const EGSTN_HitboxSpace Space = Track.GetEffectiveSpace(Spec);
			const FName Socket = Track.GetEffectiveSocket(Spec);
			if (!HasValidExtent(Spec.Shape))
			{
				Add(Out, true, FString::Printf(TEXT("Track %d, hitbox %d: the shape has no volume (a radius or half extent is not positive, or a capsule is shorter than its radius)."), Index, HitboxIndex));
			}
			if (Space == EGSTN_HitboxSpace::BakedSocket)
			{
				if (Socket.IsNone())
				{
					Add(Out, true, FString::Printf(TEXT("Track %d, hitbox %d: a BakedSocket hitbox names no socket."), Index, HitboxIndex));
				}
				else if (const FGSTN_BakedSocketFrames* Baked = Data.BakedSockets.Find(Socket))
				{
					if (Baked->Frames.Num() < Data.TotalFrames)
					{
						Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d: socket '%s' is baked for %d frames, the timeline has %d (the last frame holds)."), Index, HitboxIndex, *Socket.ToString(), Baked->Frames.Num(), Data.TotalFrames));
					}
				}
				else
				{
					Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d: socket '%s' has no baked frames yet (run the baking tool)."), Index, HitboxIndex, *Socket.ToString()));
				}
			}
			for (int32 KeyIndex = 1; KeyIndex < Spec.Keys.Num(); ++KeyIndex)
			{
				if (Spec.Keys[KeyIndex].Frame <= Spec.Keys[KeyIndex - 1].Frame)
				{
					Add(Out, true, FString::Printf(TEXT("Track %d, hitbox %d: the keys are not sorted by strictly increasing frame (key %d)."), Index, HitboxIndex, KeyIndex));
					break;
				}
			}
			CheckReach(Index, HitboxIndex, Spec, Out);
			CheckHitData(TEXT("base"), Index, HitboxIndex, Spec.Data, Out);
			for (const TPair<FGameplayTag, FGSTN_HitVariant>& Pair : Spec.RelationshipVariants)
			{
				const FGSTN_HitDataOverride& Override = Pair.Value.Override;
				if (Override.Overrides(EGSTN_HitDataField::HitType) && !Override.Values.IsNormalHitType())
				{
					Add(Out, false, FString::Printf(TEXT("Track %d, hitbox %d (variant %s): HitType %s is data only in M4 and behaves as Normal."), Index, HitboxIndex, *Pair.Key.ToString(), *Override.Values.HitType.ToString()));
				}
			}
		}
	}
}

FGSTN_TimelineValidationContext FGSTN_TimelineValidation::MakeContext(const FGSTN_CombatTimelineData& Data, float TickRate, int32 DefaultOverrideFrames)
{
	FGSTN_TimelineValidationContext Context;
	Context.TickRate = TickRate;
	Context.DefaultOverrideFrames = DefaultOverrideFrames;

	// Never loads: a montage that is not in memory is simply not checked
	if (const UAnimMontage* Montage = Data.Montage.Get())
	{
		Context.MontageLengthSeconds = Montage->GetPlayLength();
		if (!Data.MontageSection.IsNone())
		{
			const int32 SectionIndex = Montage->GetSectionIndex(Data.MontageSection);
			if (SectionIndex != INDEX_NONE)
			{
				Context.MontageSectionSeconds = Montage->GetSectionLength(SectionIndex);
			}
		}
	}
	return Context;
}

void FGSTN_TimelineValidation::Validate(const FGSTN_CombatTimelineData& Data, const FGSTN_TimelineValidationContext& Context, TArray<FGSTN_TimelineMessage>& OutMessages)
{
	const int32 Total = Data.TotalFrames;

	if (Data.FirstActionableFrame > Total)
	{
		Add(OutMessages, true, FString::Printf(TEXT("FirstActionableFrame (%d) is after TotalFrames (%d)."), Data.FirstActionableFrame, Total));
	}

	if (Data.Tail.bHasTail)
	{
		if (Data.Tail.StartFrame > Total)
		{
			Add(OutMessages, false, FString::Printf(TEXT("Tail start (%d) is after TotalFrames (%d): it is clamped to the end and the tail is empty."), Data.Tail.StartFrame, Total));
		}
		const int32 TailStart = Data.GetTailStartFrame();
		if (TailStart < Data.FirstActionableFrame)
		{
			Add(OutMessages, false, FString::Printf(TEXT("The tail starts at frame %d, before FirstActionableFrame (%d): anything could cancel the locked part."), TailStart, Data.FirstActionableFrame));
		}
		if (Data.Tail.BlendOutFrames > Total - TailStart)
		{
			Add(OutMessages, false, FString::Printf(TEXT("Tail blend-out (%d frames) is longer than the tail (%d): it is clamped."), Data.Tail.BlendOutFrames, FMath::Max(Total - TailStart, 0)));
		}
	}

	// Deferred commit: the cost, events, movement and hitboxes start where the override window ends
	const int32 Commit = Data.ResolveOverrideFrames(Context.DefaultOverrideFrames);
	if (Commit > Total)
	{
		Add(OutMessages, true, FString::Printf(TEXT("The override window (%d frames) is longer than the timeline (%d)."), Commit, Total));
	}
	else if (Commit > Data.FirstActionableFrame)
	{
		Add(OutMessages, false, FString::Printf(TEXT("The override window (%d frames) ends after FirstActionableFrame (%d)."), Commit, Data.FirstActionableFrame));
	}

	for (int32 Index = 0; Index < Data.Tracks.Num(); ++Index)
	{
		const FGSTN_TimelineTrack* Track = Data.Tracks[Index].GetPtr<FGSTN_TimelineTrack>();
		if (!Track)
		{
			Add(OutMessages, true, FString::Printf(TEXT("Track %d is empty."), Index));
			continue;
		}

		const EGSTN_TimelineTrackKind Kind = Track->GetKind();
		const bool bPoint = Kind == EGSTN_TimelineTrackKind::Event || Kind == EGSTN_TimelineTrackKind::WeaponSwitch;
		const int32 KeyFrame = Kind == EGSTN_TimelineTrackKind::WeaponSwitch ? static_cast<const FGSTN_TimelineTrack_WeaponSwitch*>(Track)->SwapFrame : Track->StartFrame;

		if (bPoint)
		{
			if (Total > 0 && KeyFrame >= Total)
			{
				Add(OutMessages, true, FString::Printf(TEXT("Track %d fires at frame %d, outside the timeline (%d frames)."), Index, KeyFrame, Total));
			}
		}
		else
		{
			if (Track->EndFrame <= Track->StartFrame)
			{
				Add(OutMessages, true, FString::Printf(TEXT("Track %d has an empty range [%d, %d)."), Index, Track->StartFrame, Track->EndFrame));
			}
			if (Track->EndFrame > Total)
			{
				Add(OutMessages, false, FString::Printf(TEXT("Track %d ends at frame %d, after TotalFrames (%d)."), Index, Track->EndFrame, Total));
			}
		}

		switch (Kind)
		{
		case EGSTN_TimelineTrackKind::Event:
		case EGSTN_TimelineTrackKind::Movement:
		case EGSTN_TimelineTrackKind::WeaponSwitch:
		case EGSTN_TimelineTrackKind::Hitbox:
			if (KeyFrame < Commit)
			{
				Add(OutMessages, true, FString::Printf(TEXT("Track %d starts at frame %d, before the deferred commit (frame %d): a timeline that is replaced in its override window must not have acted yet."), Index, KeyFrame, Commit));
			}
			break;
		default:
			break;
		}

		if (Kind == EGSTN_TimelineTrackKind::Hitbox)
		{
			const FGSTN_TimelineTrack_Hitbox* HitboxTrack = static_cast<const FGSTN_TimelineTrack_Hitbox*>(Track);
			CheckSelector(TEXT("Hitbox"), Index, HitboxTrack->Part, Context, OutMessages, /*bRequired*/ false);
			CheckHitboxes(Index, *HitboxTrack, Data, OutMessages);
			CheckReachGroups(Index, *HitboxTrack, OutMessages);
		}
		else if (Kind == EGSTN_TimelineTrackKind::Hurtbox)
		{
			// The move's own hurtboxes (owner 2026-11-16): only the placement matters, the hit data of its shapes is never read
			const FGSTN_TimelineTrack_Hurtbox* HurtTrack = static_cast<const FGSTN_TimelineTrack_Hurtbox*>(Track);
			if (HurtTrack->Hitboxes.IsEmpty())
			{
				Add(OutMessages, false, FString::Printf(TEXT("Track %d (Hurtbox) has no shape: it adds nothing."), Index));
			}
			for (int32 ShapeIndex = 0; ShapeIndex < HurtTrack->Hitboxes.Num(); ++ShapeIndex)
			{
				const FGSTN_HitboxSpec& Spec = HurtTrack->Hitboxes[ShapeIndex];
				const EGSTN_HitboxSpace Space = HurtTrack->GetEffectiveSpace(Spec);
				if (Space == EGSTN_HitboxSpace::WorldAtMoveStart || Space == EGSTN_HitboxSpace::Projectile)
				{
					Add(OutMessages, true, FString::Printf(TEXT("Track %d (Hurtbox), shape %d: a hurtbox lives on the body, use Root or BakedSocket (this one is never placed)."), Index, ShapeIndex));
				}
				else if (Space == EGSTN_HitboxSpace::BakedSocket)
				{
					const FName Socket = HurtTrack->GetEffectiveSocket(Spec);
					const FGSTN_BakedSocketFrames* Baked = Data.BakedSockets.Find(Socket);
					if (Socket.IsNone() || !Baked || Baked->Frames.IsEmpty())
					{
						Add(OutMessages, false, FString::Printf(TEXT("Track %d (Hurtbox), shape %d: socket '%s' is not baked, so the shape is not placed. Bake the timeline."), Index, ShapeIndex, *Socket.ToString()));
					}
				}
			}
		}
		else if (Kind == EGSTN_TimelineTrackKind::HurtboxModifier)
		{
			const FGSTN_TimelineTrack_HurtboxModifier* Modifier = static_cast<const FGSTN_TimelineTrack_HurtboxModifier*>(Track);
			// Names and tags in the lists address hurtboxes by themselves; the part selector is checked when it is used or when nothing is
			if (!Modifier->Part.IsEmpty() || Modifier->IsEmpty())
			{
				CheckSelector(TEXT("HurtboxModifier"), Index, Modifier->Part, Context, OutMessages);
			}
			if (Modifier->Kind == EGSTN_HurtboxModifierKind::Armor && !Modifier->ArmorThreshold.IsSet())
			{
				Add(OutMessages, false, FString::Printf(TEXT("Track %d (HurtboxModifier): an Armor window with no ArmorThreshold staggers on every hit, so it does nothing."), Index));
			}
		}
	}

	// Air Momentum tracks (owner 2026-12-04): a charge filter needs a Charge Hold, the entry bit needs an index under 32. Warnings: the move still plays
	{
		TArray<FString> AirMessages;
		FGSTN_AirMomentumTrackLogic::Validate(Data, TEXT("Air Momentum"), AirMessages);
		for (FString& Text : AirMessages)
		{
			Add(OutMessages, false, MoveTemp(Text));
		}
	}

	// Montage length against the frames. Only when the length is known: a soft pointer is never loaded here
	if (Context.MontageLengthSeconds >= 0.f && Context.TickRate > 0.f && Data.MontagePlayRate > 0.f)
	{
		const float Seconds = (!Data.MontageSection.IsNone() && Context.MontageSectionSeconds >= 0.f) ? Context.MontageSectionSeconds : Context.MontageLengthSeconds;
		const float MontageFrames = Seconds / Data.MontagePlayRate * Context.TickRate;
		if (FMath::Abs(MontageFrames - static_cast<float>(Total)) > 1.f)
		{
			Add(OutMessages, false, FString::Printf(TEXT("The montage lasts %.1f frames at the play rate, TotalFrames is %d."), MontageFrames, Total));
		}
	}

	if (Data.bHasRicochetResponse)
	{
		const FGSTN_RicochetResponse& Response = Data.RicochetResponse;
		if (!Response.IsAuthored())
		{
			Add(OutMessages, false, TEXT("A ricochet response is enabled but has no recoil frames: it is ignored."));
		}
		else if (Response.bHasMovement)
		{
			if (Response.Movement.EndFrame <= Response.Movement.StartFrame)
			{
				Add(OutMessages, true, FString::Printf(TEXT("The recoil movement has an empty range [%d, %d)."), Response.Movement.StartFrame, Response.Movement.EndFrame));
			}
			if (Response.Movement.EndFrame > Response.RecoilFrames)
			{
				Add(OutMessages, false, FString::Printf(TEXT("The recoil movement ends at frame %d, after the recoil (%d frames)."), Response.Movement.EndFrame, Response.RecoilFrames));
			}
		}
	}

	// Plan precisione-weakpoint 2: a stab group with long active frames (an aerial thrust) usually wants to finish its swing on a hard part.
	// Per hitbox group: a move can slash with one group and thrust with another
	constexpr int32 LongStabActiveFrames = 12;
	for (int32 TrackIndex = 0; TrackIndex < Data.Tracks.Num(); ++TrackIndex)
	{
		const FGSTN_TimelineTrack_Hitbox* HitboxTrack = Data.GetHitboxTrack(TrackIndex);
		if (!HitboxTrack || HitboxTrack->Hitboxes.IsEmpty())
		{
			continue;
		}
		const FGSTN_StrikeSettings Strike = Data.ResolveStrike(TrackIndex);
		const int32 ActiveFrames = HitboxTrack->EndFrame - HitboxTrack->StartFrame;
		if (Strike.Kind == EGSTN_StrikeKind::Stab && Strike.Behaviour == EGSTN_HardSurfaceBehaviour::ImmediateRecoil && ActiveFrames > LongStabActiveFrames)
		{
			Add(OutMessages, false, FString::Printf(TEXT("Hitbox group %d is a stab with %d active frames that recoils at once on a hard part; long active stabs usually use FinishThenRecoil."), TrackIndex, ActiveFrames));
		}
		if (HitboxTrack->bHasRicochetResponse && HitboxTrack->RicochetResponse.RecoilFrames <= 0)
		{
			Add(OutMessages, false, FString::Printf(TEXT("Hitbox group %d has its own recoil switched on but no recoil frames: the move's recoil is used."), TrackIndex));
		}
	}
}
