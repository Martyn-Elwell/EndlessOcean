#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interactable.h"
#include "OpenableActor.generated.h"

class UAudioComponent;
class UCurveFloat;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** Where an openable is in its motion. */
UENUM(BlueprintType)
enum class EOpenState : uint8
{
	Closed,
	Opening,
	Open,
	Closing
};

/**
 * How something opens: a slide, a swing, or both at once (a hatch that lifts and tips). Every placed instance can
 * override it, so two doors from the same Blueprint can swing different amounts.
 *
 * Applied to the Mover component, which sits on the Hinge. So rotation turns around the hinge, and the offset is in
 * the hinge's axes (X forward, Y right, Z up, as shown by the hinge's gizmo in the Blueprint viewport).
 *
 * Unity comparison: a [Serializable] class shown inline in the Inspector. A USTRUCT is a plain value type (no
 * garbage collection, copied by value), the right choice for a bundle of settings like this.
 */
USTRUCT(BlueprintType)
struct FOpenMotion
{
	GENERATED_BODY()

	/** How far the moving part travels when fully open (a drawer sliding out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion", meta=(Units="cm"))
	FVector OpenLocationOffset = FVector::ZeroVector;

	/** How far the moving part turns when fully open (a door swinging). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion")
	FRotator OpenRotation = FRotator::ZeroRotator;

	/** Seconds to open fully. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion", meta=(ClampMin=0.05, ClampMax=10, Units="s"))
	float OpenDuration = 0.8f;

	/** Seconds to close fully. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion", meta=(ClampMin=0.05, ClampMax=10, Units="s"))
	float CloseDuration = 0.8f;

	/**
	 * Optional easing: maps progress (time 0 to 1) to how open it is (value 0 to 1). Empty = smooth ease in and
	 * out. Like a Unity AnimationCurve; create one with right-click > Miscellaneous > Curve > CurveFloat.
	 * Values outside 0 to 1 overshoot, e.g. a door that bounces off its stop.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion")
	TObjectPtr<UCurveFloat> EaseCurve;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenStateChangedSignature, AOpenableActor*, Openable, EOpenState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenableLockChangedSignature, AOpenableActor*, Openable, bool, bLocked);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOpenableLockedAttemptSignature, AOpenableActor*, Openable, AActor*, Instigator);

/**
 * Base for anything the player opens with Interact: doors, drawers, cupboards, hatches, lockers.
 *
 * Layout (see the Components panel of any subclass Blueprint):
 *  - Root
 *    - FrameMesh: the part that stays put (door frame, cabinet). Optional.
 *    - Hinge: the pivot. Move and rotate it to suit each asset; it never animates.
 *      - Mover: animated from its closed pose (identity) to the open pose in Motion. Anything attached under it
 *        moves too, so add extra moving parts (handles, glass) there in the Blueprint.
 *        - MovingMesh: the main moving part.
 *
 * Opening ticks only while moving (the rest of the time the actor costs nothing). Interacting mid-motion reverses
 * from wherever it is.
 *
 * Locks: a locked openable needs RequiredKey on the instigator's UKeyringComponent, or a script calling Unlock()
 * (a repaired panel, a solved puzzle). With no RequiredKey, only Unlock() opens it.
 *
 * FOR THE MONSTER (not built yet): Open/Close/Toggle are BlueprintCallable so the AI can use doors;
 * OnOpenStateChanged and the hearing noise (NoiseLoudness) let it react to the player using them.
 */
UCLASS(Abstract, Blueprintable,
	PrioritizeCategories=(Openable, Lock, Sound, Noise),
	HideCategories=(Replication, Networking, HLOD, Cooking, LOD, DataLayers, WorldPartition, Input))
class ENDLESSOCEAN_API AOpenableActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	AOpenableActor();

	/** Starts opening. Returns false if locked or already open/opening. Instigator may be null (scripts). */
	UFUNCTION(BlueprintCallable, Category="Openable")
	bool Open(AActor* OpenInstigator = nullptr);

	/** Starts closing. Returns false if already closed/closing. */
	UFUNCTION(BlueprintCallable, Category="Openable")
	bool Close(AActor* CloseInstigator = nullptr);

	/** Opens if closed or closing, closes if open or opening. */
	UFUNCTION(BlueprintCallable, Category="Openable")
	bool Toggle(AActor* ToggleInstigator = nullptr);

	/** Locks it. It can still be closed while locked, but not opened. */
	UFUNCTION(BlueprintCallable, Category="Lock")
	void Lock();

	/** Unlocks it (a key, a repaired panel, a solved puzzle). */
	UFUNCTION(BlueprintCallable, Category="Lock")
	void Unlock();

	UFUNCTION(BlueprintPure, Category="Lock")
	bool IsLocked() const { return bLocked; }

	/** Key needed to unlock it from Interact (may be empty). */
	UFUNCTION(BlueprintPure, Category="Lock")
	FGameplayTag GetRequiredKey() const { return RequiredKey; }

	UFUNCTION(BlueprintPure, Category="Openable")
	EOpenState GetOpenState() const { return OpenState; }

	/** True if open or opening. */
	UFUNCTION(BlueprintPure, Category="Openable")
	bool IsOpenOrOpening() const { return OpenState == EOpenState::Open || OpenState == EOpenState::Opening; }

	/** Motion progress from 0 (closed) to 1 (open), before easing. */
	UFUNCTION(BlueprintPure, Category="Openable")
	float GetOpenProgress() const { return Progress; }

	/** Started opening or closing, or finished. */
	UPROPERTY(BlueprintAssignable, Category="Openable")
	FOpenStateChangedSignature OnOpenStateChanged;

	/** Locked or unlocked. */
	UPROPERTY(BlueprintAssignable, Category="Lock")
	FOpenableLockChangedSignature OnLockChanged;

	/** Someone tried it while locked (without the key). Handy for a hint, or the monster hearing a rattle. */
	UPROPERTY(BlueprintAssignable, Category="Lock")
	FOpenableLockedAttemptSignature OnLockedAttempt;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// IInteractable
	virtual void Interact_Implementation(AActor* InteractInstigator) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	/** Hook for subclasses just before opening from fully closed (a door picks its swing direction here). */
	virtual void OnOpenStarting(AActor* OpenInstigator) {}

	/** Mover's relative transform at an eased openness (0 = closed, 1 = open; may overshoot with a curve). */
	FTransform GetMoverTransform(float EasedAlpha) const;

	/** Direction multiplier for the motion: 1 normally, -1 to open the other way (doors opening away from the player). */
	float MotionSign = 1.0f;

	/**
	 * Placeholder helper for subclasses: turns Part into a coloured box of SizeCm centred at Centre (relative to its
	 * parent), using the engine cube. A null or zero-size part is hidden instead.
	 */
	void ShapePlaceholderBox(UStaticMeshComponent* Part, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color) const;

	/** Removes a placeholder part's mesh (when real art replaces the placeholders). */
	static void ClearPlaceholderPart(UStaticMeshComponent* Part);

	/** Engine cube used for placeholder parts. Loaded once in the constructor. */
	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaceholderCube;

	/** Engine basic shape material (has a Color parameter) used for placeholder parts. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PlaceholderMaterial;

	/** Editor button: shows the open pose, to check Motion and the hinge without playing. */
	UFUNCTION(CallInEditor, Category="Openable")
	void PreviewOpen();

	/** Editor button: back to the closed pose. */
	UFUNCTION(CallInEditor, Category="Openable")
	void PreviewClosed();

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** The part that stays put. Optional: leave its mesh empty if the frame is part of the level. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> FrameMesh;

	/** The pivot. Position it per asset in the Blueprint viewport; it's never animated. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> Hinge;

	/** Animated between closed (no offset) and Motion's open pose. Attach every moving part under it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> Mover;

	/** The main moving part (door slab, drawer front). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> MovingMesh;

	/** Plays the MovingLoopSound while in motion (a creak, a slide). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UAudioComponent> MovingAudio;

	// --- Openable ---

	/** How it opens. Editable on every placed instance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Openable")
	FOpenMotion Motion;

	/** Start the level open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Openable")
	bool bStartOpen = false;

	/** Close by itself this many seconds after opening fully. 0 = stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Openable", meta=(ClampMin=0, ClampMax=120, Units="s"))
	float AutoCloseDelay = 0.0f;

	/** Prompt while closed, e.g. "Open door". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Openable")
	FText OpenPrompt;

	/** Prompt while open, e.g. "Close door". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Openable")
	FText ClosePrompt;

	// --- Lock ---

	/** Starts locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lock")
	bool bLocked = false;

	/** Key that unlocks it from Interact. Empty = only Unlock() (a script) can open it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lock", meta=(Categories="Key", EditCondition="bLocked"))
	FGameplayTag RequiredKey;

	/** Take the key off the keyring when it's used here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lock", meta=(EditCondition="bLocked"))
	bool bConsumeKey = false;

	/** Prompt while locked and the player doesn't have the key, e.g. "Locked" or "Jammed". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lock", meta=(EditCondition="bLocked"))
	FText LockedPrompt;

	/** Prompt while locked and the player has the key. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lock", meta=(EditCondition="bLocked"))
	FText UnlockPrompt;

	// --- Sound ---

	/** One-shot when it starts opening. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> OpenSound;

	/** One-shot when it finishes closing (the thud or click). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> ClosedSound;

	/** Looping sound while moving. Should loop; it's stopped when the motion ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> MovingLoopSound;

	/** One-shot when tried while locked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> LockedSound;

	/** One-shot when unlocked with a key. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound")
	TObjectPtr<USoundBase> UnlockSound;

	// --- Noise (for the monster) ---

	/**
	 * FOR THE MONSTER AI (not built yet). Loudness of the AI hearing noise reported when this opens, closes or
	 * rattles while locked. 0 = silent. Reported through UAISense_Hearing, which does nothing until an AI with
	 * hearing perception exists.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=10))
	float NoiseLoudness = 1.0f;

	/** Maximum distance the noise carries. 0 = no limit (the listener's hearing range decides). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Noise", meta=(ClampMin=0, ClampMax=10000, Units="cm"))
	float NoiseRange = 1500.0f;

private:

	EOpenState OpenState = EOpenState::Closed;

	/** Linear motion progress, 0 closed to 1 open. */
	float Progress = 0.0f;

	/** Editor-only preview state. Transient so a preview is never saved into the level. */
	UPROPERTY(Transient)
	bool bPreviewingOpen = false;

	FTimerHandle AutoCloseTimer;

	/** Moves Mover to match Progress (with easing). */
	void ApplyPose();

	/** Starts moving towards open (true) or closed (false). */
	void StartMotion(bool bOpening, AActor* MotionInstigator);

	/** Arrived at open or closed: stop ticking and sounds, start auto-close. */
	void FinishMotion();

	void SetOpenState(EOpenState NewState);

	/** Reports a hearing noise for AI (see NoiseLoudness). */
	void ReportNoise(AActor* NoiseInstigator);

	void PlaySound(USoundBase* Sound) const;
};
