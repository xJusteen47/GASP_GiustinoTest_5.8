// The per-world switch between Chaos and Jolt behind the simulation's query facade (Jolt plan J2).

#include "GSTN_SimPhysicsBackend.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GSTN_SimPhysicsLog.h"
#include "GSTN_SimPhysicsWorldScene.h"
#include "HAL/IConsoleManager.h"
#include "Sim/GSTN_SimQuery.h"
#include "UObject/ObjectKey.h"

namespace GSTNSimPhysicsBackend
{
	static TAutoConsoleVariable<int32> CVarBackend(TEXT("gstn.SimQuery.Backend"), 0,
		TEXT("Who answers the simulation's collision queries in game worlds that begin play after the change: 0 Chaos (default), 1 Jolt ")
		TEXT("(the static level copied into Jolt), 2 compare (Chaos answers, Jolt is asked too and differences are logged). Development only: ")
		TEXT("the value must come from the rollback settings handshake before matches use it."));

	/** Compare mode tolerances (plan section 4.3, the same as the validator's) */
	static constexpr double CompareDistanceTolerance = 0.5;
	static constexpr double NormalToleranceDegrees = 2.0;
	/** Every difference up to this many per world, then one in a thousand: enough to find the pattern without flooding the log */
	static constexpr int64 MaxLoggedDifferences = 100;

	struct FWorldEntry
	{
		EGSTN_SimQueryBackendMode Mode = EGSTN_SimQueryBackendMode::Chaos;
		TUniquePtr<FGSTN_SimPhysicsWorldScene> Scene;
		FString Label;
		int64 Compared = 0;
		int64 Differences = 0;
	};

	static TMap<TObjectKey<UWorld>, TUniquePtr<FWorldEntry>> Worlds;

	static FWorldEntry* Find(const UWorld& World)
	{
		if (Worlds.IsEmpty())
		{
			return nullptr;
		}
		TUniquePtr<FWorldEntry>* Entry = Worlds.Find(TObjectKey<UWorld>(&World));
		return Entry ? Entry->Get() : nullptr;
	}

	static IGSTN_SimQueryBackend& Chaos()
	{
		return FGSTN_SimQuery::GetChaosBackend();
	}

	// Compare mode

	static FString ComponentName(const UPrimitiveComponent* Component)
	{
		if (!Component)
		{
			return TEXT("none");
		}
		return FString::Printf(TEXT("%s.%s"), *GetNameSafe(Component->GetOwner()), *Component->GetName());
	}

	static FString Describe(const TCHAR* Kind, const FVector& Start, const FVector& End, int32 Channel, const FCollisionShape* Shape)
	{
		FString Text = FString::Printf(TEXT("%s %s -> %s channel %d"), Kind, *Start.ToCompactString(), *End.ToCompactString(), Channel);
		if (Shape && !Shape->IsLine())
		{
			Text += FString::Printf(TEXT(" shape %d %s"), int32(Shape->ShapeType), *Shape->GetExtent().ToCompactString());
		}
		return Text;
	}

	static void Report(FWorldEntry& Entry, const FString& Query, const FString& Reason)
	{
		++Entry.Differences;
		if (Entry.Differences <= MaxLoggedDifferences || Entry.Differences % 1000 == 0)
		{
			UE_LOG(LogGSTNSimPhysics, Warning, TEXT("GSTNSimPhysics compare [%s] %s: %s (difference %lld of %lld queries)"), *Entry.Label, *Query,
				*Reason, Entry.Differences, Entry.Compared);
		}
	}

	/** The differences between two hits that both exist: distance, normal, component, start penetrating */
	static FString HitDifference(const FHitResult& ChaosHit, const FHitResult& JoltHit)
	{
		FString Reason;
		if (ChaosHit.bStartPenetrating != JoltHit.bStartPenetrating)
		{
			Reason += FString::Printf(TEXT(" start penetrating %d vs %d;"), int32(ChaosHit.bStartPenetrating), int32(JoltHit.bStartPenetrating));
		}
		if (FMath::Abs(double(ChaosHit.Distance) - double(JoltHit.Distance)) > CompareDistanceTolerance)
		{
			Reason += FString::Printf(TEXT(" distance %.2f vs %.2f;"), ChaosHit.Distance, JoltHit.Distance);
		}
		if (FVector::DotProduct(ChaosHit.Normal, JoltHit.Normal) < FMath::Cos(FMath::DegreesToRadians(NormalToleranceDegrees)))
		{
			Reason += FString::Printf(TEXT(" normal %s vs %s;"), *FVector(ChaosHit.Normal).ToCompactString(), *FVector(JoltHit.Normal).ToCompactString());
		}
		if (ChaosHit.GetComponent() != JoltHit.GetComponent())
		{
			Reason += FString::Printf(TEXT(" component %s vs %s;"), *ComponentName(ChaosHit.GetComponent()), *ComponentName(JoltHit.GetComponent()));
		}
		return Reason;
	}

	static void CompareTest(FWorldEntry& Entry, const FString& Query, bool bChaos, bool bJolt)
	{
		++Entry.Compared;
		if (bChaos != bJolt)
		{
			Report(Entry, Query, FString::Printf(TEXT("hit %d (Chaos) vs %d (Jolt)"), int32(bChaos), int32(bJolt)));
		}
	}

	static void CompareSingle(FWorldEntry& Entry, const FString& Query, bool bChaos, const FHitResult& ChaosHit, bool bJolt, const FHitResult& JoltHit)
	{
		++Entry.Compared;
		if (bChaos != bJolt)
		{
			Report(Entry, Query, FString::Printf(TEXT("hit %d (Chaos, %s) vs %d (Jolt, %s)"), int32(bChaos), *ComponentName(ChaosHit.GetComponent()),
				int32(bJolt), *ComponentName(JoltHit.GetComponent())));
			return;
		}
		if (bChaos)
		{
			const FString Reason = HitDifference(ChaosHit, JoltHit);
			if (!Reason.IsEmpty())
			{
				Report(Entry, Query, TEXT("Chaos vs Jolt:") + Reason);
			}
		}
	}

	static void CompareMulti(FWorldEntry& Entry, const FString& Query, bool bChaos, const TArray<FHitResult>& ChaosHits, bool bJolt, const TArray<FHitResult>& JoltHits)
	{
		++Entry.Compared;
		FString Reason;
		if (bChaos != bJolt)
		{
			Reason += FString::Printf(TEXT(" blocking %d vs %d;"), int32(bChaos), int32(bJolt));
		}
		if (ChaosHits.Num() != JoltHits.Num())
		{
			Reason += FString::Printf(TEXT(" %d hits vs %d;"), ChaosHits.Num(), JoltHits.Num());
		}
		for (int32 Index = 0; Index < FMath::Min(ChaosHits.Num(), JoltHits.Num()); ++Index)
		{
			const FString HitReason = HitDifference(ChaosHits[Index], JoltHits[Index]);
			if (!HitReason.IsEmpty())
			{
				Reason += FString::Printf(TEXT(" hit %d:%s"), Index, *HitReason);
			}
		}
		if (!Reason.IsEmpty())
		{
			Report(Entry, Query, TEXT("Chaos vs Jolt:") + Reason);
		}
	}

	static FString OverlapSet(const TArray<FOverlapResult>& Overlaps)
	{
		TArray<FString> Names;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			Names.Add(FString::Printf(TEXT("%s%s"), *ComponentName(Overlap.GetComponent()), Overlap.bBlockingHit ? TEXT("(block)") : TEXT("")));
		}
		Names.Sort();
		return FString::Join(Names, TEXT(","));
	}

	static void CompareOverlaps(FWorldEntry& Entry, const FString& Query, bool bChaos, const TArray<FOverlapResult>& ChaosOverlaps, bool bJolt,
		const TArray<FOverlapResult>& JoltOverlaps)
	{
		++Entry.Compared;
		const FString ChaosSet = OverlapSet(ChaosOverlaps);
		const FString JoltSet = OverlapSet(JoltOverlaps);
		if (bChaos != bJolt || ChaosSet != JoltSet)
		{
			Report(Entry, Query, FString::Printf(TEXT("Chaos %d [%s] vs Jolt %d [%s]"), int32(bChaos), *ChaosSet, int32(bJolt), *JoltSet));
		}
	}

	/** The backend installed in the facade: per world, Chaos, Jolt or both */
	class FSwitchBackend final : public IGSTN_SimQueryBackend
	{
	public:
		virtual const TCHAR* GetName() const override { return TEXT("Chaos or Jolt per world (gstn.SimQuery.Backend)"); }

		virtual bool LineTraceTestByChannel(const UWorld& World, const FVector& Start, const FVector& End, ECollisionChannel Channel,
			const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().LineTraceTestByChannel(World, Start, End, Channel, Params, Response);
			}
			const bool bJolt = Entry->Scene->LineTraceTestByChannel(Start, End, Channel, Params, Response);
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return bJolt;
			}
			const bool bChaos = Chaos().LineTraceTestByChannel(World, Start, End, Channel, Params, Response);
			CompareTest(*Entry, Describe(TEXT("LineTraceTest"), Start, End, Channel, nullptr), bChaos, bJolt);
			return bChaos;
		}

		virtual bool LineTraceSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel,
			const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().LineTraceSingleByChannel(World, OutHit, Start, End, Channel, Params, Response);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->LineTraceSingleByChannel(OutHit, Start, End, Channel, Params, Response);
			}
			FHitResult JoltHit;
			const bool bJolt = Entry->Scene->LineTraceSingleByChannel(JoltHit, Start, End, Channel, Params, Response);
			const bool bChaos = Chaos().LineTraceSingleByChannel(World, OutHit, Start, End, Channel, Params, Response);
			CompareSingle(*Entry, Describe(TEXT("LineTraceSingle"), Start, End, Channel, nullptr), bChaos, OutHit, bJolt, JoltHit);
			return bChaos;
		}

		virtual bool LineTraceMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, ECollisionChannel Channel,
			const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().LineTraceMultiByChannel(World, OutHits, Start, End, Channel, Params, Response);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->LineTraceMultiByChannel(OutHits, Start, End, Channel, Params, Response);
			}
			TArray<FHitResult> JoltHits;
			const bool bJolt = Entry->Scene->LineTraceMultiByChannel(JoltHits, Start, End, Channel, Params, Response);
			const bool bChaos = Chaos().LineTraceMultiByChannel(World, OutHits, Start, End, Channel, Params, Response);
			CompareMulti(*Entry, Describe(TEXT("LineTraceMulti"), Start, End, Channel, nullptr), bChaos, OutHits, bJolt, JoltHits);
			return bChaos;
		}

		virtual bool LineTraceSingleByObjectType(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End,
			const FCollisionObjectQueryParams& ObjectParams, const FCollisionQueryParams& Params) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().LineTraceSingleByObjectType(World, OutHit, Start, End, ObjectParams, Params);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->LineTraceSingleByObjectType(OutHit, Start, End, ObjectParams, Params);
			}
			FHitResult JoltHit;
			const bool bJolt = Entry->Scene->LineTraceSingleByObjectType(JoltHit, Start, End, ObjectParams, Params);
			const bool bChaos = Chaos().LineTraceSingleByObjectType(World, OutHit, Start, End, ObjectParams, Params);
			CompareSingle(*Entry, Describe(TEXT("LineTraceSingleByObjectType"), Start, End, ObjectParams.GetQueryBitfield(), nullptr), bChaos, OutHit,
				bJolt, JoltHit);
			return bChaos;
		}

		virtual bool SweepTestByChannel(const UWorld& World, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel,
			const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().SweepTestByChannel(World, Start, End, Rot, Channel, Shape, Params, Response);
			}
			const bool bJolt = Entry->Scene->SweepTestByChannel(Start, End, Rot, Channel, Shape, Params, Response);
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return bJolt;
			}
			const bool bChaos = Chaos().SweepTestByChannel(World, Start, End, Rot, Channel, Shape, Params, Response);
			CompareTest(*Entry, Describe(TEXT("SweepTest"), Start, End, Channel, &Shape), bChaos, bJolt);
			return bChaos;
		}

		virtual bool SweepTestByObjectType(const UWorld& World, const FVector& Start, const FVector& End, const FQuat& Rot,
			const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().SweepTestByObjectType(World, Start, End, Rot, ObjectParams, Shape, Params);
			}
			const bool bJolt = Entry->Scene->SweepTestByObjectType(Start, End, Rot, ObjectParams, Shape, Params);
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return bJolt;
			}
			const bool bChaos = Chaos().SweepTestByObjectType(World, Start, End, Rot, ObjectParams, Shape, Params);
			CompareTest(*Entry, Describe(TEXT("SweepTestByObjectType"), Start, End, ObjectParams.GetQueryBitfield(), &Shape), bChaos, bJolt);
			return bChaos;
		}

		virtual bool SweepSingleByChannel(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().SweepSingleByChannel(World, OutHit, Start, End, Rot, Channel, Shape, Params, Response);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->SweepSingleByChannel(OutHit, Start, End, Rot, Channel, Shape, Params, Response);
			}
			FHitResult JoltHit;
			const bool bJolt = Entry->Scene->SweepSingleByChannel(JoltHit, Start, End, Rot, Channel, Shape, Params, Response);
			const bool bChaos = Chaos().SweepSingleByChannel(World, OutHit, Start, End, Rot, Channel, Shape, Params, Response);
			CompareSingle(*Entry, Describe(TEXT("SweepSingle"), Start, End, Channel, &Shape), bChaos, OutHit, bJolt, JoltHit);
			return bChaos;
		}

		virtual bool SweepMultiByChannel(const UWorld& World, TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().SweepMultiByChannel(World, OutHits, Start, End, Rot, Channel, Shape, Params, Response);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->SweepMultiByChannel(OutHits, Start, End, Rot, Channel, Shape, Params, Response);
			}
			TArray<FHitResult> JoltHits;
			const bool bJolt = Entry->Scene->SweepMultiByChannel(JoltHits, Start, End, Rot, Channel, Shape, Params, Response);
			const bool bChaos = Chaos().SweepMultiByChannel(World, OutHits, Start, End, Rot, Channel, Shape, Params, Response);
			CompareMulti(*Entry, Describe(TEXT("SweepMulti"), Start, End, Channel, &Shape), bChaos, OutHits, bJolt, JoltHits);
			return bChaos;
		}

		virtual bool SweepSingleByObjectType(const UWorld& World, FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot,
			const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().SweepSingleByObjectType(World, OutHit, Start, End, Rot, ObjectParams, Shape, Params);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->SweepSingleByObjectType(OutHit, Start, End, Rot, ObjectParams, Shape, Params);
			}
			FHitResult JoltHit;
			const bool bJolt = Entry->Scene->SweepSingleByObjectType(JoltHit, Start, End, Rot, ObjectParams, Shape, Params);
			const bool bChaos = Chaos().SweepSingleByObjectType(World, OutHit, Start, End, Rot, ObjectParams, Shape, Params);
			CompareSingle(*Entry, Describe(TEXT("SweepSingleByObjectType"), Start, End, ObjectParams.GetQueryBitfield(), &Shape), bChaos, OutHit,
				bJolt, JoltHit);
			return bChaos;
		}

		virtual bool OverlapBlockingTestByChannel(const UWorld& World, const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel,
			const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().OverlapBlockingTestByChannel(World, Pos, Rot, Channel, Shape, Params, Response);
			}
			const bool bJolt = Entry->Scene->OverlapBlockingTestByChannel(Pos, Rot, Channel, Shape, Params, Response);
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return bJolt;
			}
			const bool bChaos = Chaos().OverlapBlockingTestByChannel(World, Pos, Rot, Channel, Shape, Params, Response);
			CompareTest(*Entry, Describe(TEXT("OverlapBlockingTest"), Pos, Pos, Channel, &Shape), bChaos, bJolt);
			return bChaos;
		}

		virtual bool OverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
			ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params, const FCollisionResponseParams& Response) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().OverlapMultiByChannel(World, OutOverlaps, Pos, Rot, Channel, Shape, Params, Response);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->OverlapMultiByChannel(OutOverlaps, Pos, Rot, Channel, Shape, Params, Response);
			}
			TArray<FOverlapResult> JoltOverlaps;
			const bool bJolt = Entry->Scene->OverlapMultiByChannel(JoltOverlaps, Pos, Rot, Channel, Shape, Params, Response);
			const bool bChaos = Chaos().OverlapMultiByChannel(World, OutOverlaps, Pos, Rot, Channel, Shape, Params, Response);
			CompareOverlaps(*Entry, Describe(TEXT("OverlapMulti"), Pos, Pos, Channel, &Shape), bChaos, OutOverlaps, bJolt, JoltOverlaps);
			return bChaos;
		}

		virtual bool OverlapMultiByObjectType(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot,
			const FCollisionObjectQueryParams& ObjectParams, const FCollisionShape& Shape, const FCollisionQueryParams& Params) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().OverlapMultiByObjectType(World, OutOverlaps, Pos, Rot, ObjectParams, Shape, Params);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->OverlapMultiByObjectType(OutOverlaps, Pos, Rot, ObjectParams, Shape, Params);
			}
			TArray<FOverlapResult> JoltOverlaps;
			const bool bJolt = Entry->Scene->OverlapMultiByObjectType(JoltOverlaps, Pos, Rot, ObjectParams, Shape, Params);
			const bool bChaos = Chaos().OverlapMultiByObjectType(World, OutOverlaps, Pos, Rot, ObjectParams, Shape, Params);
			CompareOverlaps(*Entry, Describe(TEXT("OverlapMultiByObjectType"), Pos, Pos, ObjectParams.GetQueryBitfield(), &Shape), bChaos, OutOverlaps,
				bJolt, JoltOverlaps);
			return bChaos;
		}

		virtual bool ComponentOverlapMultiByChannel(const UWorld& World, TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* Component,
			const FVector& Pos, const FQuat& Rot, ECollisionChannel Channel, const FComponentQueryParams& Params) override
		{
			FWorldEntry* Entry = Find(World);
			if (!Entry)
			{
				return Chaos().ComponentOverlapMultiByChannel(World, OutOverlaps, Component, Pos, Rot, Channel, Params);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->ComponentOverlapMultiByChannel(OutOverlaps, Component, Pos, Rot, Channel, Params);
			}
			TArray<FOverlapResult> JoltOverlaps;
			const bool bJolt = Entry->Scene->ComponentOverlapMultiByChannel(JoltOverlaps, Component, Pos, Rot, Channel, Params);
			const bool bChaos = Chaos().ComponentOverlapMultiByChannel(World, OutOverlaps, Component, Pos, Rot, Channel, Params);
			const FCollisionShape Shape = Component ? Component->GetCollisionShape() : FCollisionShape();
			CompareOverlaps(*Entry, Describe(TEXT("ComponentOverlapMulti"), Pos, Pos, Channel, &Shape), bChaos, OutOverlaps, bJolt, JoltOverlaps);
			return bChaos;
		}

		virtual bool MoveComponent(USceneComponent& Component, const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit,
			EMoveComponentFlags MoveFlags, ETeleportType Teleport) override
		{
			const UWorld* World = Component.GetWorld();
			FWorldEntry* Entry = World ? Find(*World) : nullptr;
			if (!Entry)
			{
				return Chaos().MoveComponent(Component, Delta, NewRotation, bSweep, OutHit, MoveFlags, Teleport);
			}
			if (Entry->Mode == EGSTN_SimQueryBackendMode::Jolt)
			{
				return Entry->Scene->MoveComponent(Component, Delta, NewRotation, bSweep, OutHit, MoveFlags, Teleport);
			}
			// Jolt first, without moving, so both start from the same place; then Chaos moves the component for real
			const FVector Start = Component.GetComponentLocation();
			FHitResult JoltHit;
			FVector JoltLocation;
			Entry->Scene->ComputeMove(Component, Delta, NewRotation, bSweep, MoveFlags, JoltHit, JoltLocation);
			FHitResult LocalHit;
			FHitResult& ChaosHit = OutHit ? *OutHit : LocalHit;
			const bool bMoved = Chaos().MoveComponent(Component, Delta, NewRotation, bSweep, &ChaosHit, MoveFlags, Teleport);

			++Entry->Compared;
			FString Reason;
			const FVector ChaosLocation = Component.GetComponentLocation();
			if (FVector::Dist(ChaosLocation, JoltLocation) > CompareDistanceTolerance)
			{
				Reason += FString::Printf(TEXT(" end %s vs %s;"), *ChaosLocation.ToCompactString(), *JoltLocation.ToCompactString());
			}
			if (ChaosHit.bBlockingHit != JoltHit.bBlockingHit)
			{
				Reason += FString::Printf(TEXT(" blocking %d vs %d (%s vs %s);"), int32(ChaosHit.bBlockingHit), int32(JoltHit.bBlockingHit),
					*ComponentName(ChaosHit.GetComponent()), *ComponentName(JoltHit.GetComponent()));
			}
			else if (ChaosHit.bBlockingHit)
			{
				Reason += HitDifference(ChaosHit, JoltHit);
			}
			if (!Reason.IsEmpty())
			{
				const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(&Component);
				const FCollisionShape Shape = Primitive ? Primitive->GetCollisionShape() : FCollisionShape();
				Report(*Entry, Describe(TEXT("MoveComponent"), Start, Start + Delta, Primitive ? int32(Primitive->GetCollisionObjectType()) : -1, &Shape),
					TEXT("Chaos vs Jolt:") + Reason);
			}
			return bMoved;
		}
	};

	static FSwitchBackend SwitchBackend;
}

// No file-scope using-directive: in the module's unity build it would reach the files compiled after this one

IGSTN_SimQueryBackend& FGSTN_SimPhysicsBackend::Get()
{
	return GSTNSimPhysicsBackend::SwitchBackend;
}

void FGSTN_SimPhysicsBackend::RegisterWorld(const UWorld& World)
{
	using namespace GSTNSimPhysicsBackend;
	const int32 Value = CVarBackend.GetValueOnGameThread();
	if (Value != 1 && Value != 2)
	{
		Worlds.Remove(TObjectKey<UWorld>(&World));
		return;
	}
	TUniquePtr<FWorldEntry> Entry = MakeUnique<FWorldEntry>();
	Entry->Mode = Value == 1 ? EGSTN_SimQueryBackendMode::Jolt : EGSTN_SimQueryBackendMode::Compare;
	const ENetMode NetMode = World.GetNetMode();
	Entry->Label = FString::Printf(TEXT("%s %s"), NetMode == NM_Client ? TEXT("client") : NetMode == NM_ListenServer ? TEXT("host")
		: NetMode == NM_DedicatedServer ? TEXT("server") : TEXT("standalone"), *World.GetName());
	Entry->Scene = FGSTN_SimPhysicsWorldScene::Build(World);
	UE_LOG(LogGSTNSimPhysics, Display, TEXT("GSTNSimPhysics: [%s] queries answered by %s"), *Entry->Label,
		Entry->Mode == EGSTN_SimQueryBackendMode::Jolt ? TEXT("Jolt") : TEXT("Chaos, compared with Jolt"));
	Worlds.Add(TObjectKey<UWorld>(&World), MoveTemp(Entry));
}

void FGSTN_SimPhysicsBackend::UnregisterWorld(const UWorld& World)
{
	using namespace GSTNSimPhysicsBackend;
	const TObjectKey<UWorld> Key(&World);
	const FWorldEntry* Entry = Find(World);
	if (Entry && Entry->Mode == EGSTN_SimQueryBackendMode::Compare)
	{
		UE_LOG(LogGSTNSimPhysics, Display, TEXT("GSTNSimPhysics compare [%s]: %lld queries, %lld differences"), *Entry->Label, Entry->Compared,
			Entry->Differences);
	}
	Worlds.Remove(Key);
}

EGSTN_SimQueryBackendMode FGSTN_SimPhysicsBackend::GetMode(const UWorld& World)
{
	const GSTNSimPhysicsBackend::FWorldEntry* Entry = GSTNSimPhysicsBackend::Find(World);
	return Entry ? Entry->Mode : EGSTN_SimQueryBackendMode::Chaos;
}

const FGSTN_SimPhysicsWorldScene* FGSTN_SimPhysicsBackend::GetScene(const UWorld& World)
{
	const GSTNSimPhysicsBackend::FWorldEntry* Entry = GSTNSimPhysicsBackend::Find(World);
	return Entry ? Entry->Scene.Get() : nullptr;
}

void FGSTN_SimPhysicsBackend::BeginFrame(const UWorld* World, int32 Frame)
{
	if (GSTNSimPhysicsBackend::FWorldEntry* Entry = World ? GSTNSimPhysicsBackend::Find(*World) : nullptr)
	{
		Entry->Scene->OnBeginFrame();
	}
}
