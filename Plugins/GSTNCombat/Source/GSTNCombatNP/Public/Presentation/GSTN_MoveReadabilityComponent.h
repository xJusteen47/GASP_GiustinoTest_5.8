// Combat presentation, greybox readability (#141, owner 2026-12-05 1A 3A): the hitbox blade, the automatic swing trail and the hit flash.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GSTN_PresentationTypes.h"
#include "Presentation/GSTN_MoveReadability.h"
#include "GSTN_MoveReadabilityComponent.generated.h"

class UGSTN_CombatSimComponent;
class UGSTN_CombatTableSet;
class UGSTN_GA_BaseCombat;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;

/** What a swing trail event tells a Blueprint */
USTRUCT(BlueprintType)
struct GSTNCOMBATNP_API FGSTN_SwingTrailEvent
{
	GENERATED_BODY()

	/** The move the trail belongs to */
	UPROPERTY(BlueprintReadOnly, Category = "Readability")
	TSubclassOf<UGSTN_GA_BaseCombat> Move;

	/** Its move asset, None for a move bound by class */
	UPROPERTY(BlueprintReadOnly, Category = "Readability")
	TObjectPtr<const UGSTN_MoveDefinition> MoveDefinition = nullptr;

	/** The hitbox group (track index in the timeline) the trail follows */
	UPROPERTY(BlueprintReadOnly, Category = "Readability")
	int32 TrackIndex = INDEX_NONE;

	/** The simulation frame the move started on */
	UPROPERTY(BlueprintReadOnly, Category = "Readability")
	int32 MoveStartFrame = INDEX_NONE;

	/** The trail's Niagara component (None without an effect). Do not keep it: it returns to a pool */
	UPROPERTY(BlueprintReadOnly, Category = "Readability")
	TObjectPtr<UNiagaraComponent> Trail = nullptr;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGSTN_OnSwingTrailBegin, const FGSTN_SwingTrailEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGSTN_OnSwingTrailEnd, const FGSTN_SwingTrailEvent&, Event, bool, bInterrupted);

/**
 * Makes a move readable before its animation and its effects exist (greybox, #141):
 *  - Hitbox blade: every hitbox the move has open this frame, drawn as a solid see-through shape where it really is (the same carriers as the
 *    attacker step, FGSTN_CombatAttacker::CollectHitboxShapes, on the drawn body), lingering a moment after it closes so a 2-frame poke shows.
 *  - Swing trail: a ribbon behind the tip of each open hitbox group, from the first active frame to the last; its particles make the tail.
 *    Automatic on every move (owner 3A); a move with its own trail window (Cosmetic.Trail) keeps its own.
 *  - Hit flash: the owner's visible meshes flash white for a few frames when it is hit (the Presentation.Event.Hit of its presentation).
 * Defaults on this component, per move on the move asset (FGSTN_MoveReadabilityExt), per context in a Blueprint child (Resolve Move Readability).
 *
 * Presentation only, like UGSTN_MoveCosmeticsComponent: every drawn frame it reads the latest presented combat state and diffs it, so a
 * rollback, a re-simulation or a correction never fires anything twice; nothing here is read by a simulation or replicated. The greybox
 * subsystem adds it to every greybox pawn; a character Blueprint can add it by hand. Off on a dedicated server.
 */
UCLASS(Blueprintable, ClassGroup = (GSTN), meta = (BlueprintSpawnableComponent))
class GSTNCOMBATNP_API UGSTN_MoveReadabilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGSTN_MoveReadabilityComponent();

	/** What every move gets when neither its asset nor a Blueprint says otherwise */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability")
	FGSTN_MoveReadabilityExt Defaults;

	/** Blade and trail colour (the greybox sets the kit's colour); a move asset may override it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability")
	FLinearColor Color = FLinearColor(1.f, 0.35f, 0.05f, 1.f);

	/** Opacity of an open hitbox's blade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Blade", meta = (ClampMin = "0", ClampMax = "1"))
	float BladeOpacity = 0.45f;

	/**
	 * Multiplies the blade colour (it is emissive, unlit): above 1 so the see-through blade still reads as the kit colour over a dark floor
	 * (the project's VFX materials run at 2 or more)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Blade", meta = (ClampMin = "0", ClampMax = "20"))
	float BladeBrightness = 3.f;

	/** Seconds a closed blade stays, fading out, so a 2-3 frame active window can be seen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Blade", meta = (ClampMin = "0", ForceUnits = "s"))
	float BladeLingerSeconds = 0.12f;

	/** Translucent unlit material with a Color (vector) and an Opacity (scalar) parameter: the blade and the hit flash */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Readability")
	TSoftObjectPtr<UMaterialInterface> SolidMaterial;

	/** The default trail (exposes User.Width, User.Tint, User.Intensity) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Readability|Trail")
	TSoftObjectPtr<UNiagaraSystem> TrailEffect;

	/** Pause the trail while the attacker is in hitstop, so the frozen contact frame shows the swing where it was */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Trail")
	bool bFreezeTrailInHitstop = true;

	/** Flash the owner's visible meshes when it is hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Hit Flash")
	bool bHitFlash = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Hit Flash")
	FLinearColor HitFlashColor = FLinearColor::White;

	/** Multiplies the flash colour (emissive), so white reads as white and not as flat grey */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Hit Flash", meta = (ClampMin = "0", ClampMax = "20"))
	float HitFlashBrightness = 4.f;

	/** Peak opacity of the flash, fading to 0 over HitFlashSeconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Hit Flash", meta = (ClampMin = "0", ClampMax = "1"))
	float HitFlashOpacity = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Hit Flash", meta = (ClampMin = "0", ForceUnits = "s"))
	float HitFlashSeconds = 0.08f;

	/** How long a trail that began is remembered, so a correction that drops its move for a moment never starts it twice */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Readability|Trail", meta = (ClampMin = "0", ForceUnits = "s"))
	float MemorySeconds = 2.f;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Readability")
	FGSTN_OnSwingTrailBegin OnSwingTrailBegin;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Readability")
	FGSTN_OnSwingTrailEnd OnSwingTrailEnd;

	/** Blade shapes drawn now and trails live now, "blades,trails,trailsBegan,flashes", for the harness. Not state */
	UFUNCTION(BlueprintCallable, Category = "Combat|Debug")
	FString GetReadabilityInfo() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * How this move reads here and now. Default: the move asset's Greybox Readability extension when it has one, else Defaults. Override in a
	 * Blueprint child for a context (a stance, a charge, a kit, an enemy): Resolved holds the default answer
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat|Readability")
	FGSTN_MoveReadabilityExt ResolveMoveReadability(TSubclassOf<UGSTN_GA_BaseCombat> Move, const UGSTN_MoveDefinition* MoveDefinition,
		const FGSTN_MoveReadabilityExt& Resolved);

	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "Combat|Readability", meta = (DisplayName = "On Swing Trail Begin"))
	void K2_OnSwingTrailBegin(const FGSTN_SwingTrailEvent& Event);

	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "Combat|Readability", meta = (DisplayName = "On Swing Trail End"))
	void K2_OnSwingTrailEnd(const FGSTN_SwingTrailEvent& Event, bool bInterrupted);

	/** The owner was hit (after the flash started); override for more (a shake of the capsule, a sound) */
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "Combat|Readability", meta = (DisplayName = "On Hit Flash"))
	void K2_OnHitFlash(float Intensity);

private:
	struct FTrail
	{
		FGSTN_SwingTrailKey Key;
		FGSTN_SwingTrailEvent Event;
		TWeakObjectPtr<UNiagaraComponent> Effect;
		float WidthScale = 1.f;
		bool bPaused = false;
	};

	UFUNCTION()
	void HandlePresentationEvent(const FGSTN_PresentationEvent& Event, float Intensity);

	bool LoadContent();
	void BindPresentation();
	void UpdateBlades(TConstArrayView<FGSTN_AttackerDebugShape> Shapes, const FLinearColor& BladeColor, float Opacity);
	UStaticMeshComponent* AcquirePiece(int32 Index, UStaticMesh* Mesh, const FTransform& Transform, const FLinearColor& BladeColor, float Opacity);
	void HideBlades(int32 FromPiece);
	void BeginTrail(const FGSTN_SwingTrailKey& Key, const FGSTN_SwingTrailPoint& Point, const FGSTN_MoveReadabilityExt& Readability,
		const FLinearColor& TrailColor, const UGSTN_GA_BaseCombat* Move, const UGSTN_MoveDefinition* Definition);
	void EndTrail(const FGSTN_SwingTrailTracker::FEnded& Ended);
	void UpdateHitFlash(double Now);
	void SetOverlay(UMaterialInterface* Overlay);

	TWeakObjectPtr<UGSTN_CombatSimComponent> Combat;
	FGSTN_SwingTrailTracker Tracker;
	TArray<FTrail> Trails;
	FGSTN_TimelineFrameResult Scratch;
	TArray<FGSTN_AttackerDebugShape> Shapes;
	TArray<FGSTN_AttackerDebugShape> LingerShapes;
	TArray<FGSTN_AttackerDebugShape> ExtraShapes;
	/** The run and timeline frame drawn last tick: a proxy's presented frame can jump several frames, whose hitboxes are drawn too */
	int32 LastEntry = INDEX_NONE;
	int32 LastRunStartFrame = INDEX_NONE;
	int32 LastTimelineFrame = INDEX_NONE;
	FLinearColor LingerColor = FLinearColor::White;
	double LingerSince = -1.0;
	int32 NumPiecesShown = 0;

	/** Hit flash: the overlay instance and when it began; the meshes it is on, with what they had before */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMaterial;
	double FlashStart = -1.0;
	TArray<TPair<TWeakObjectPtr<UMeshComponent>, TWeakObjectPtr<UMaterialInterface>>> FlashMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedSolid;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> LoadedTrail;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;
	/** Trail systems of move assets, kept alive once loaded */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedContent;
	/** The blade pieces (pooled: shown, moved and hidden, never destroyed while playing) and their material instances, by index */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PieceComponents;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PieceMaterials;

	bool bContentTried = false;
	bool bPresentationBound = false;
	bool bWasInHitstop = false;
	int32 NumTrailsBegan = 0;
	int32 NumFlashes = 0;
	/** Blade pieces made at BeginPlay, so the first blade is not a frame late (registering a component) */
	static constexpr int32 PrewarmPieces = 3;
};
