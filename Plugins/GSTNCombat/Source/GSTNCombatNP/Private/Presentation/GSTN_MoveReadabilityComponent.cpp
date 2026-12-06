// Combat presentation, greybox readability (#141): the hitbox blade, the automatic swing trail and the hit flash.

#include "Presentation/GSTN_MoveReadabilityComponent.h"

#include "Abilities/GSTN_GA_BaseCombat.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GSTN_PresentationComponent.h"
#include "GSTN_PresentationTags.h"
#include "GSTN_PresentationTypes.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Presentation/GSTN_MoveCosmeticsComponent.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Simulation/GSTN_CombatSimTypes.h"
#include "Simulation/GSTN_CombatTableSet.h"

DEFINE_LOG_CATEGORY_STATIC(LogGSTNReadability, Log, All);

namespace GSTNReadability
{
	static TAutoConsoleVariable<int32> CVarBlade(TEXT("gstn.Readability.Blade"), 1,
		TEXT("Greybox readability (#141): 1 draws the open hitboxes of a move as solid see-through shapes (the blade), 0 off. ")
		TEXT("Only on pawns with a UGSTN_MoveReadabilityComponent (every greybox pawn)."), ECVF_Default);
	static TAutoConsoleVariable<int32> CVarTrail(TEXT("gstn.Readability.Trail"), 1,
		TEXT("Greybox readability (#141): 1 draws a swing trail behind the tip of each open hitbox group, 0 off."), ECVF_Default);
	static TAutoConsoleVariable<int32> CVarHitFlash(TEXT("gstn.Readability.HitFlash"), 1,
		TEXT("Greybox readability (#141): 1 flashes a hit character's meshes white for a few frames, 0 off."), ECVF_Default);

	static const TCHAR* SphereMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	static const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	static const TCHAR* CylinderMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	/** The engine basic shapes are 100 cm across (the cylinder 100 cm tall) */
	static constexpr double BasicShapeSize = 100.0;

	static const FName ColorParameter(TEXT("Color"));
	static const FName OpacityParameter(TEXT("Opacity"));
	static const FName TrailSizeParameter(TEXT("User.SizeScale"));
	static const FName TrailTintParameter(TEXT("User.Tint"));
	static const FName TrailIntensityParameter(TEXT("User.Intensity"));

	/** At most this many frames a proxy skipped between two ticks are looked at for hitboxes it would otherwise never draw */
	static constexpr int32 MaxCatchUpFrames = 8;

	/** An emissive colour scaled, alpha kept */
	static FLinearColor Brighter(const FLinearColor& Color, float Scale)
	{
		return FLinearColor(Color.R * Scale, Color.G * Scale, Color.B * Scale, Color.A);
	}
}

UGSTN_MoveReadabilityComponent::UGSTN_MoveReadabilityComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// After the frame's simulation and the mesh's smoothing, so the shapes sit where the body is drawn this frame
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(false);
	SolidMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/GSTN/Greybox/M_GSTN_ReadabilitySolid.M_GSTN_ReadabilitySolid")));
	TrailEffect = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/GSTNPresentation/VFX/NS_GSTN_SwingTrail.NS_GSTN_SwingTrail")));
}

void UGSTN_MoveReadabilityComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Combat = GetOwner() ? GetOwner()->FindComponentByClass<UGSTN_CombatSimComponent>() : nullptr;
	BindPresentation();
	// Make and register a few blade pieces now, hidden: a piece registered on the frame a hitbox opens is drawn a frame late
	LoadContent();
	for (int32 Index = 0; Index < PrewarmPieces; ++Index)
	{
		AcquirePiece(Index, SphereMesh, FTransform::Identity, Color, 0.f);
	}
	HideBlades(0);
}

void UGSTN_MoveReadabilityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FGSTN_SwingTrailTracker::FDelta Delta;
	Tracker.EndAll(Delta);
	for (const FGSTN_SwingTrailTracker::FEnded& Ended : Delta.Ended)
	{
		EndTrail(Ended);
	}
	Trails.Reset();
	SetOverlay(nullptr);
	for (UStaticMeshComponent* Piece : PieceComponents)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	PieceComponents.Reset();
	PieceMaterials.Reset();
	if (UGSTN_PresentationComponent* Presentation = GetOwner() ? GetOwner()->FindComponentByClass<UGSTN_PresentationComponent>() : nullptr)
	{
		Presentation->OnPresentationEvent.RemoveDynamic(this, &UGSTN_MoveReadabilityComponent::HandlePresentationEvent);
	}
	Super::EndPlay(EndPlayReason);
}

FString UGSTN_MoveReadabilityComponent::GetReadabilityInfo() const
{
	return FString::Printf(TEXT("%d,%d,%d,%d"), NumPiecesShown, Trails.Num(), NumTrailsBegan, NumFlashes);
}

void UGSTN_MoveReadabilityComponent::BindPresentation()
{
	if (bPresentationBound)
	{
		return;
	}
	// The presentation component may be added after this one (UGSTN_CombatSimComponent adds its adapter at BeginPlay): retried from the tick
	if (UGSTN_PresentationComponent* Presentation = GetOwner() ? GetOwner()->FindComponentByClass<UGSTN_PresentationComponent>() : nullptr)
	{
		Presentation->OnPresentationEvent.AddUniqueDynamic(this, &UGSTN_MoveReadabilityComponent::HandlePresentationEvent);
		bPresentationBound = true;
	}
}

bool UGSTN_MoveReadabilityComponent::LoadContent()
{
	if (!bContentTried)
	{
		bContentTried = true;
		LoadedSolid = SolidMaterial.IsNull() ? nullptr : SolidMaterial.LoadSynchronous();
		LoadedTrail = TrailEffect.IsNull() ? nullptr : TrailEffect.LoadSynchronous();
		SphereMesh = LoadObject<UStaticMesh>(nullptr, GSTNReadability::SphereMeshPath);
		CubeMesh = LoadObject<UStaticMesh>(nullptr, GSTNReadability::CubeMeshPath);
		CylinderMesh = LoadObject<UStaticMesh>(nullptr, GSTNReadability::CylinderMeshPath);
		if (!LoadedSolid)
		{
			UE_LOG(LogGSTNReadability, Warning, TEXT("%s: no solid material %s (run Tools/GAS/greybox/setup_greybox_assets.py, step readability): no blade, no hit flash"),
				*GetNameSafe(GetOwner()), *SolidMaterial.ToString());
		}
		if (!LoadedTrail)
		{
			UE_LOG(LogGSTNReadability, Warning, TEXT("%s: no trail system %s (run Tools/GAS/setup_presentation_vfx.py, run_swing_trail): no default swing trail"),
				*GetNameSafe(GetOwner()), *TrailEffect.ToString());
		}
	}
	return true;
}

FGSTN_MoveReadabilityExt UGSTN_MoveReadabilityComponent::ResolveMoveReadability_Implementation(TSubclassOf<UGSTN_GA_BaseCombat> Move,
	const UGSTN_MoveDefinition* MoveDefinition, const FGSTN_MoveReadabilityExt& Resolved)
{
	return Resolved;
}

void UGSTN_MoveReadabilityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	LoadContent();
	BindPresentation();
	const double Now = GetWorld()->GetTimeSeconds();
	UpdateHitFlash(Now);

	UGSTN_CombatSimComponent* CombatComponent = Combat.Get();
	const FGSTN_CombatSyncState* Sync = CombatComponent ? CombatComponent->GetSyncState() : nullptr;
	int32 TimelineFrame = INDEX_NONE;
	int32 Entry = INDEX_NONE;
	const FGSTN_CombatTimelineData* Timeline = CombatComponent ? CombatComponent->GetPresentedTimeline(TimelineFrame, Entry) : nullptr;
	FTransform Root = FTransform::Identity;
	if (Timeline && !CombatComponent->GetPresentedCombatRoot(Root))
	{
		Timeline = nullptr;
	}

	const FGSTN_CombatSyncCore* Core = Sync ? &Sync->Core : nullptr;
	const UGSTN_CombatTableSet* Tables = (Core && Timeline) ? CombatComponent->FindTableSet(Core->TableRevision) : nullptr;
	const UGSTN_GA_BaseCombat* Move = (Tables && Tables->TimelineRegistry.IsValidIndex(Entry) && *Tables->TimelineRegistry[Entry])
		? GetDefault<UGSTN_GA_BaseCombat>(Tables->TimelineRegistry[Entry]) : nullptr;
	const UGSTN_MoveDefinition* Definition = Tables ? Tables->GetMoveDefinition(Entry) : nullptr;

	FGSTN_MoveReadabilityExt Readability = Defaults;
	if (Move)
	{
		if (const FGSTN_MoveReadabilityExt* Own = Definition ? Definition->FindExtension<FGSTN_MoveReadabilityExt>() : nullptr)
		{
			Readability = *Own;
		}
		Readability = ResolveMoveReadability(Move->GetClass(), Definition, Readability);
		FGSTN_CombatAttacker::CollectHitboxShapes(*Timeline, TimelineFrame, *Core, Root, Scratch, Shapes);
		// A simulated proxy's presented frame advances in jumps (one per network update): a 2-3 frame window can fall between two ticks.
		// Then the newest skipped frame with open hitboxes is drawn now (on the body as it is drawn now), so every client sees the blade
		const bool bSameRun = Entry == LastEntry && Core->TimelineStartFrame == LastRunStartFrame && LastTimelineFrame != INDEX_NONE;
		if (Shapes.IsEmpty() && bSameRun && TimelineFrame > LastTimelineFrame + 1)
		{
			const int32 Oldest = FMath::Max(LastTimelineFrame + 1, TimelineFrame - GSTNReadability::MaxCatchUpFrames);
			for (int32 Skipped = TimelineFrame - 1; Skipped >= Oldest && Shapes.IsEmpty(); --Skipped)
			{
				FGSTN_CombatAttacker::CollectHitboxShapes(*Timeline, Skipped, *Core, Root, Scratch, Shapes);
			}
		}
		LastEntry = Entry;
		LastRunStartFrame = Core->TimelineStartFrame;
		LastTimelineFrame = TimelineFrame;
	}
	else
	{
		Shapes.Reset();
		LastEntry = INDEX_NONE;
		LastRunStartFrame = INDEX_NONE;
		LastTimelineFrame = INDEX_NONE;
	}
	const FLinearColor MoveColor = Readability.bOverrideColor ? Readability.Color : Color;

	// Blade: the open hitboxes, then the last ones fading for a moment
	if (Move && Readability.bHitboxBlade && GSTNReadability::CVarBlade.GetValueOnGameThread() != 0 && LoadedSolid && !Shapes.IsEmpty())
	{
		UpdateBlades(Shapes, MoveColor, BladeOpacity);
		LingerShapes = Shapes;
		LingerColor = MoveColor;
		LingerSince = Now;
	}
	else if (LingerSince >= 0.0 && GSTNReadability::CVarBlade.GetValueOnGameThread() != 0)
	{
		const float Opacity = BladeOpacity * FGSTN_MoveReadability::LingerOpacity(Now - LingerSince, BladeLingerSeconds);
		if (Opacity > 0.f)
		{
			UpdateBlades(LingerShapes, LingerColor, Opacity);
		}
		else
		{
			HideBlades(0);
			LingerSince = -1.0;
		}
	}
	else
	{
		HideBlades(0);
		LingerSince = -1.0;
	}

	// Swing trails: one per open hitbox group, unless the move draws its own
	TArray<FGSTN_SwingTrailPoint, TInlineAllocator<4>> Points;
	TArray<int32, TInlineAllocator<4>> LiveTracks;
	const bool bTrail = Move && Readability.bSwingTrail && GSTNReadability::CVarTrail.GetValueOnGameThread() != 0
		&& !FGSTN_MoveReadability::HasOwnTrail(UGSTN_MoveCosmeticsComponent::ResolveWindows(Tables, Entry, Move));
	if (bTrail)
	{
		// Outside the active frames, the wind-up and the follow-through of the hitboxes on a hand or a foot
		TConstArrayView<FGSTN_AttackerDebugShape> TrailShapes = Shapes;
		if (Shapes.IsEmpty())
		{
			FGSTN_CombatAttacker::CollectSwingTipShapes(*Timeline, TimelineFrame, *Core, Root, Readability.TrailLeadInFrames, Readability.TrailFollowThroughFrames,
				Scratch, ExtraShapes);
			TrailShapes = ExtraShapes;
		}
		TArray<FGSTN_SwingTrailPoint> AllPoints;
		FGSTN_MoveReadability::TrailPoints(TrailShapes, Root.GetLocation(), AllPoints);
		for (const FGSTN_SwingTrailPoint& Point : AllPoints)
		{
			Points.Add(Point);
			LiveTracks.Add(Point.TrackIndex);
		}
	}
	FGSTN_SwingTrailTracker::FDelta Delta;
	Tracker.Update(Move ? Entry : INDEX_NONE, Core ? Core->TimelineStartFrame : INDEX_NONE, LiveTracks, Now, MemorySeconds, Delta);
	for (const FGSTN_SwingTrailTracker::FEnded& Ended : Delta.Ended)
	{
		EndTrail(Ended);
	}
	for (const FGSTN_SwingTrailKey& Key : Delta.Began)
	{
		if (const FGSTN_SwingTrailPoint* Point = Points.FindByPredicate([&Key](const FGSTN_SwingTrailPoint& Item) { return Item.TrackIndex == Key.TrackIndex; }))
		{
			BeginTrail(Key, *Point, Readability, MoveColor, Move, Definition);
		}
	}
	for (FTrail& Trail : Trails)
	{
		const FGSTN_SwingTrailPoint* Point = Points.FindByPredicate([&Trail](const FGSTN_SwingTrailPoint& Item) { return Item.TrackIndex == Trail.Key.TrackIndex; });
		UNiagaraComponent* Effect = Trail.Effect.Get();
		if (Point && Effect)
		{
			Effect->SetWorldLocation(Point->Location);
		}
	}

	const int32 Frame = Core ? Core->Input.History.GetLatestFrame() : INDEX_NONE;
	const bool bHitstop = Frame != INDEX_NONE && Core->IsInHitstop(Frame);
	if (bHitstop != bWasInHitstop || bHitstop)
	{
		for (FTrail& Trail : Trails)
		{
			const bool bPause = bHitstop && bFreezeTrailInHitstop;
			UNiagaraComponent* Effect = Trail.Effect.Get();
			if (Effect && Trail.bPaused != bPause)
			{
				Effect->SetPaused(bPause);
				Trail.bPaused = bPause;
			}
		}
		bWasInHitstop = bHitstop;
	}
}

UStaticMeshComponent* UGSTN_MoveReadabilityComponent::AcquirePiece(int32 Index, UStaticMesh* Mesh, const FTransform& Transform, const FLinearColor& BladeColor,
	float Opacity)
{
	if (!Mesh || !LoadedSolid)
	{
		return nullptr;
	}
	while (PieceComponents.Num() <= Index)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCastShadow(false);
		Piece->SetCanEverAffectNavigation(false);
		// Not attached: placed in the world every frame, so the greybox (which hides what hangs on the driver) never hides it
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->RegisterComponent();
		PieceComponents.Add(Piece);
		PieceMaterials.Add(UMaterialInstanceDynamic::Create(LoadedSolid, Piece));
		Piece->SetMaterial(0, PieceMaterials.Last());
	}
	UStaticMeshComponent* Piece = PieceComponents[Index];
	if (Piece->GetStaticMesh() != Mesh)
	{
		Piece->SetStaticMesh(Mesh);
		Piece->SetMaterial(0, PieceMaterials[Index]);
	}
	Piece->SetWorldTransform(Transform);
	if (UMaterialInstanceDynamic* Material = PieceMaterials[Index])
	{
		Material->SetVectorParameterValue(GSTNReadability::ColorParameter, BladeColor);
		Material->SetScalarParameterValue(GSTNReadability::OpacityParameter, Opacity);
	}
	Piece->SetHiddenInGame(false);
	Piece->SetVisibility(true);
	return Piece;
}

void UGSTN_MoveReadabilityComponent::UpdateBlades(TConstArrayView<FGSTN_AttackerDebugShape> BladeShapes, const FLinearColor& MoveColor, float Opacity)
{
	using namespace GSTNReadability;
	const FLinearColor BladeColor = Brighter(MoveColor, BladeBrightness);
	int32 Used = 0;
	for (const FGSTN_AttackerDebugShape& Debug : BladeShapes)
	{
		const FTransform World = Debug.Shape.Local * Debug.World;
		const FVector Center = World.GetLocation();
		const FQuat Rotation = World.GetRotation();
		const FVector Scale = World.GetScale3D().GetAbs();
		switch (Debug.Shape.Type)
		{
		case EGSTN_ShapeType::Sphere:
		{
			const double Diameter = 2.0 * Debug.Shape.Extent.X * Scale.GetMax();
			AcquirePiece(Used++, SphereMesh, FTransform(Rotation, Center, FVector(Diameter / BasicShapeSize)), BladeColor, Opacity);
			break;
		}
		case EGSTN_ShapeType::Capsule:
		{
			// A cylinder between the two hemisphere centres plus a sphere at each end (Extent.Z is the half height with the hemispheres)
			const double Radius = Debug.Shape.Extent.X * FMath::Max(Scale.X, Scale.Y);
			const double HalfHeight = FMath::Max(Debug.Shape.Extent.Z * Scale.Z, Radius);
			const double Cylinder = 2.0 * (HalfHeight - Radius);
			const FVector Axis = Rotation.GetAxisZ();
			const FVector Ball(2.0 * Radius / BasicShapeSize);
			if (Cylinder > UE_KINDA_SMALL_NUMBER)
			{
				AcquirePiece(Used++, CylinderMesh, FTransform(Rotation, Center, FVector(2.0 * Radius / BasicShapeSize, 2.0 * Radius / BasicShapeSize,
					Cylinder / BasicShapeSize)), BladeColor, Opacity);
			}
			AcquirePiece(Used++, SphereMesh, FTransform(Rotation, Center + Axis * (HalfHeight - Radius), Ball), BladeColor, Opacity);
			if (Cylinder > UE_KINDA_SMALL_NUMBER)
			{
				AcquirePiece(Used++, SphereMesh, FTransform(Rotation, Center - Axis * (HalfHeight - Radius), Ball), BladeColor, Opacity);
			}
			break;
		}
		case EGSTN_ShapeType::Box:
		default:
			AcquirePiece(Used++, CubeMesh, FTransform(Rotation, Center, 2.0 * Debug.Shape.Extent * Scale / BasicShapeSize), BladeColor, Opacity);
			break;
		}
	}
	HideBlades(Used);
	NumPiecesShown = Used;
}

void UGSTN_MoveReadabilityComponent::HideBlades(int32 FromPiece)
{
	for (int32 Index = FromPiece; Index < PieceComponents.Num(); ++Index)
	{
		if (UStaticMeshComponent* Piece = PieceComponents[Index]; Piece && Piece->IsVisible())
		{
			Piece->SetVisibility(false);
		}
	}
	NumPiecesShown = FMath::Min(NumPiecesShown, FromPiece);
}

void UGSTN_MoveReadabilityComponent::BeginTrail(const FGSTN_SwingTrailKey& Key, const FGSTN_SwingTrailPoint& Point, const FGSTN_MoveReadabilityExt& Readability,
	const FLinearColor& TrailColor, const UGSTN_GA_BaseCombat* Move, const UGSTN_MoveDefinition* Definition)
{
	UNiagaraSystem* System = LoadedTrail;
	if (!Readability.TrailEffect.IsNull())
	{
		System = Readability.TrailEffect.LoadSynchronous();
		if (System)
		{
			LoadedContent.AddUnique(System);
		}
	}
	++NumTrailsBegan;
	FTrail& Trail = Trails.AddDefaulted_GetRef();
	Trail.Key = Key;
	Trail.WidthScale = Readability.TrailWidthScale;
	Trail.Event.Move = Move ? Move->GetClass() : nullptr;
	Trail.Event.MoveDefinition = Definition;
	Trail.Event.TrackIndex = Key.TrackIndex;
	Trail.Event.MoveStartFrame = Key.RunStartFrame;
	if (System)
	{
		// World space and unattached: the component is moved onto the tip every frame and the particles stay behind it (the tail)
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Point.Location, FRotator::ZeroRotator, FVector::OneVector,
			false, false, ENCPoolMethod::ManualRelease, true);
		if (Effect)
		{
			const double Width = FMath::Max(2.0 * Point.Radius * Trail.WidthScale, 1.0);
			Effect->SetVariableVec2(GSTNReadability::TrailSizeParameter, FVector2D(Width / GSTNReadability::BasicShapeSize));
			Effect->SetVariableLinearColor(GSTNReadability::TrailTintParameter, TrailColor);
			Effect->SetVariableFloat(GSTNReadability::TrailIntensityParameter, 1.f);
			Effect->Activate(true);
		}
		Trail.Effect = Effect;
		Trail.Event.Trail = Effect;
	}
	const FGSTN_SwingTrailEvent Event = Trail.Event;
	K2_OnSwingTrailBegin(Event);
	OnSwingTrailBegin.Broadcast(Event);
}

void UGSTN_MoveReadabilityComponent::EndTrail(const FGSTN_SwingTrailTracker::FEnded& Ended)
{
	const int32 Index = Trails.IndexOfByPredicate([&Ended](const FTrail& Trail) { return Trail.Key == Ended.Key; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	FTrail Trail = Trails[Index];
	Trails.RemoveAt(Index);
	if (UNiagaraComponent* Effect = Trail.Effect.Get())
	{
		Effect->SetPaused(false);
		if (Ended.bInterrupted)
		{
			Effect->DeactivateImmediate();
		}
		else
		{
			// The tail's particles finish on their own; the pool takes the component back afterwards
			Effect->Deactivate();
		}
		Effect->ReleaseToPool();
	}
	FGSTN_SwingTrailEvent Event = Trail.Event;
	Event.Trail = nullptr;
	K2_OnSwingTrailEnd(Event, Ended.bInterrupted);
	OnSwingTrailEnd.Broadcast(Event, Ended.bInterrupted);
}

void UGSTN_MoveReadabilityComponent::HandlePresentationEvent(const FGSTN_PresentationEvent& Event, float Intensity)
{
	if (!bHitFlash || GSTNReadability::CVarHitFlash.GetValueOnGameThread() == 0 || !Event.EventTag.MatchesTag(GSTNPresentationTags::Hit.GetTag()))
	{
		return;
	}
	LoadContent();
	if (!LoadedSolid)
	{
		return;
	}
	if (!FlashMaterial)
	{
		FlashMaterial = UMaterialInstanceDynamic::Create(LoadedSolid, this);
	}
	FlashMaterial->SetVectorParameterValue(GSTNReadability::ColorParameter, GSTNReadability::Brighter(HitFlashColor, HitFlashBrightness));
	FlashMaterial->SetScalarParameterValue(GSTNReadability::OpacityParameter, HitFlashOpacity);
	SetOverlay(FlashMaterial);
	FlashStart = GetWorld()->GetTimeSeconds();
	++NumFlashes;
	K2_OnHitFlash(Intensity);
}

void UGSTN_MoveReadabilityComponent::UpdateHitFlash(double Now)
{
	if (FlashStart < 0.0 || !FlashMaterial)
	{
		return;
	}
	const float Opacity = HitFlashOpacity * FGSTN_MoveReadability::LingerOpacity(Now - FlashStart, HitFlashSeconds);
	if (Opacity <= 0.f)
	{
		SetOverlay(nullptr);
		FlashStart = -1.0;
		return;
	}
	FlashMaterial->SetScalarParameterValue(GSTNReadability::OpacityParameter, Opacity);
}

void UGSTN_MoveReadabilityComponent::SetOverlay(UMaterialInterface* Overlay)
{
	if (!Overlay)
	{
		for (const TPair<TWeakObjectPtr<UMeshComponent>, TWeakObjectPtr<UMaterialInterface>>& Item : FlashMeshes)
		{
			if (UMeshComponent* Mesh = Item.Key.Get())
			{
				Mesh->SetOverlayMaterial(Item.Value.Get());
			}
		}
		FlashMeshes.Reset();
		return;
	}
	if (!FlashMeshes.IsEmpty())
	{
		// Already flashing: the same meshes take the new instance (the opacity restarts)
		for (const TPair<TWeakObjectPtr<UMeshComponent>, TWeakObjectPtr<UMaterialInterface>>& Item : FlashMeshes)
		{
			if (UMeshComponent* Mesh = Item.Key.Get())
			{
				Mesh->SetOverlayMaterial(Overlay);
			}
		}
		return;
	}
	TInlineComponentArray<UMeshComponent*> Meshes(GetOwner());
	for (UMeshComponent* Mesh : Meshes)
	{
		// Only what is drawn: the greybox capsule and its kit pieces, or the real body; never the blade pieces of this component
		if (!Mesh || !Mesh->IsVisible() || Mesh->bHiddenInGame || PieceComponents.Contains(Cast<UStaticMeshComponent>(Mesh)))
		{
			continue;
		}
		FlashMeshes.Emplace(Mesh, Mesh->GetOverlayMaterial());
		Mesh->SetOverlayMaterial(Overlay);
	}
}
