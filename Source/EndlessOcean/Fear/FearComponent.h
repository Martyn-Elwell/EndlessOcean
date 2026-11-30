#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FearComponent.generated.h"

/** Broad bands of fear, for systems that switch behaviour rather than scale it (voice lines, music stems). */
UENUM(BlueprintType)
enum class EFearLevel : uint8
{
	Calm,
	Uneasy,
	Afraid,
	Terrified
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFearChangedSignature, float, NormalizedFear);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFearLevelChangedSignature, EFearLevel, NewLevel, EFearLevel, OldLevel);

/**
 * The player's fear, from 0 (calm) to 1 (terrified). Hidden from the HUD on purpose: the player feels it through
 * camera sway (USurvivorCameraModifier), panting and desperate voice lines (UFearAudioComponent).
 *
 * What raises it:
 *  - Darkness. After DarknessGracePeriod seconds unlit (checked with ULightingSubsystem), fear creeps up, but never
 *    past DarknessFearCap: darkness alone makes you nervous, not terrified.
 *  - The monster, through NotifyMonsterSighted and SetMonsterThreat. Nothing calls these yet; the monster AI will.
 *  - Anything else, through AddFear (a jump scare, a scripted event).
 *
 * It falls again in light, after a short delay with nothing scary happening.
 *
 * Two values are kept: the raw fear the rules work on, and a smoothed copy that eases towards it. Effects and
 * OnFearChanged use the smoothed value, so a sudden spike swells in over a moment instead of popping.
 *
 * Updates on a timer (10 times a second by default), not Tick.
 */
UCLASS(ClassGroup=(EndlessOcean), PrioritizeCategories=(Darkness, Monster, Recovery, Levels, Fear), meta=(BlueprintSpawnableComponent))
class ENDLESSOCEAN_API UFearComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UFearComponent();

	/** Fear from 0 to 1, smoothed. Use this for effects. */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetFearNormalized() const { return SmoothedFear; }

	/** Fear from 0 to 1, raw (jumps instantly on a spike). */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetRawFear() const { return Fear; }

	/** Current fear band (from the smoothed value). */
	UFUNCTION(BlueprintPure, Category="Fear")
	EFearLevel GetFearLevel() const { return FearLevel; }

	/** True if the owner was unlit at the last update. */
	UFUNCTION(BlueprintPure, Category="Fear")
	bool IsInDarkness() const { return bInDarkness; }

	/** Seconds the owner has been unlit (0 while lit). */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetTimeInDarkness() const { return TimeInDarkness; }

	/** Adds fear (clamped to 1). A scripted scare, a loud noise nearby. */
	UFUNCTION(BlueprintCallable, Category="Fear")
	void AddFear(float Amount);

	/** Removes fear (clamped to 0). A safe room, a calming moment. */
	UFUNCTION(BlueprintCallable, Category="Fear")
	void ReduceFear(float Amount);

	/** Sets fear directly. bInstant also snaps the smoothed value, so effects change immediately (debugging). */
	UFUNCTION(BlueprintCallable, Category="Fear")
	void SetFear(float NewFear, bool bInstant = false);

	/**
	 * FOR THE MONSTER AI. Not called yet: wire this up once the monster exists.
	 *
	 * Call when the player first sees (or is seen by) the monster. Adds MonsterSightedFear as a sudden spike.
	 * Calls for the same monster within MonsterSightedCooldown are ignored, so it's safe to call every time the
	 * monster's perception updates.
	 */
	UFUNCTION(BlueprintCallable, Category="Fear|Monster")
	void NotifyMonsterSighted(AActor* Monster);

	/**
	 * FOR THE MONSTER AI. Not called yet: wire this up once the monster exists.
	 *
	 * How threatening the monster is right now, 0 to 1: a mix of how close it is and how aware of the player it is
	 * (the AI decides). While above 0, fear rises at MonsterThreatFearRate times the threat and can't fall below
	 * the threat times MonsterThreatFloor. Set back to 0 when the monster loses the player.
	 */
	UFUNCTION(BlueprintCallable, Category="Fear|Monster")
	void SetMonsterThreat(float NormalizedThreat);

	/** Current monster threat, 0 to 1. */
	UFUNCTION(BlueprintPure, Category="Fear|Monster")
	float GetMonsterThreat() const { return MonsterThreat; }

	/** Smoothed fear changed. Broadcast only when it actually moves. */
	UPROPERTY(BlueprintAssignable, Category="Fear")
	FFearChangedSignature OnFearChanged;

	/** The fear band changed. */
	UPROPERTY(BlueprintAssignable, Category="Fear")
	FFearLevelChangedSignature OnFearLevelChanged;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Darkness ---

	/** Whether being in the dark raises fear at all. */
	UPROPERTY(EditAnywhere, Category="Darkness")
	bool bDarknessRaisesFear = true;

	/** Seconds in the dark before fear starts rising. Long enough that crossing a dark doorway doesn't count. */
	UPROPERTY(EditAnywhere, Category="Darkness", meta=(EditCondition="bDarknessRaisesFear", EditConditionHides, ClampMin=0, ClampMax=60, Units="s"))
	float DarknessGracePeriod = 4.0f;

	/** Fear gained per second in the dark, after the grace period. 0.03 takes about 23 s to reach 0.7. */
	UPROPERTY(EditAnywhere, Category="Darkness", meta=(EditCondition="bDarknessRaisesFear", EditConditionHides, ClampMin=0, ClampMax=1))
	float DarknessFearRate = 0.03f;

	/** Darkness alone never raises fear above this. */
	UPROPERTY(EditAnywhere, Category="Darkness", meta=(EditCondition="bDarknessRaisesFear", EditConditionHides, ClampMin=0, ClampMax=1, UIMin=0, UIMax=1))
	float DarknessFearCap = 0.7f;

	// --- Monster ---

	/** Instant fear added by NotifyMonsterSighted. */
	UPROPERTY(EditAnywhere, Category="Monster", meta=(ClampMin=0, ClampMax=1))
	float MonsterSightedFear = 0.35f;

	/** NotifyMonsterSighted for the same monster is ignored for this long after a spike. */
	UPROPERTY(EditAnywhere, Category="Monster", meta=(ClampMin=0, ClampMax=120, Units="s"))
	float MonsterSightedCooldown = 8.0f;

	/** Fear gained per second at full monster threat (scaled down by lower threat). */
	UPROPERTY(EditAnywhere, Category="Monster", meta=(ClampMin=0, ClampMax=2))
	float MonsterThreatFearRate = 0.3f;

	/** While threatened, fear can't fall below threat times this. 0.8 = a monster at full threat keeps fear at least 0.8. */
	UPROPERTY(EditAnywhere, Category="Monster", meta=(ClampMin=0, ClampMax=1))
	float MonsterThreatFloor = 0.8f;

	// --- Recovery ---

	/** Seconds after the last fear increase before fear starts falling. */
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin=0, ClampMax=60, Units="s"))
	float RecoveryDelay = 3.0f;

	/** Fear lost per second in the light with no threat. 0.05 takes 20 s from terrified to calm. */
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin=0, ClampMax=1))
	float RecoveryRate = 0.05f;

	/**
	 * Recovery speed in the dark, as a fraction of RecoveryRate. Fear above DarknessFearCap (left over from the
	 * monster) still drains slowly in the dark, down to the cap.
	 */
	UPROPERTY(EditAnywhere, Category="Recovery", meta=(ClampMin=0, ClampMax=1))
	float DarkRecoveryScale = 0.3f;

	// --- Levels ---

	/** Smoothed fear at or above this is Uneasy. */
	UPROPERTY(EditAnywhere, Category="Levels", meta=(ClampMin=0, ClampMax=1))
	float UneasyThreshold = 0.25f;

	/** Smoothed fear at or above this is Afraid. */
	UPROPERTY(EditAnywhere, Category="Levels", meta=(ClampMin=0, ClampMax=1))
	float AfraidThreshold = 0.5f;

	/** Smoothed fear at or above this is Terrified. */
	UPROPERTY(EditAnywhere, Category="Levels", meta=(ClampMin=0, ClampMax=1))
	float TerrifiedThreshold = 0.8f;

	// --- General ---

	/** How quickly the smoothed fear (used by effects) follows the raw value. Lower swells in more slowly. */
	UPROPERTY(EditAnywhere, Category="Fear", meta=(ClampMin=0.1, ClampMax=20))
	float SmoothingSpeed = 2.5f;

	/** How often fear updates (and the darkness check runs). */
	UPROPERTY(EditAnywhere, Category="Fear", meta=(ClampMin=0.02, ClampMax=0.5, Units="s"))
	float UpdateInterval = 0.1f;

private:

	/** Raw fear, 0 to 1. */
	float Fear = 0.0f;

	/** Fear eased towards the raw value; what effects and OnFearChanged use. */
	float SmoothedFear = 0.0f;

	/** Last smoothed value broadcast, to avoid broadcasting tiny changes. */
	float LastBroadcastFear = -1.0f;

	EFearLevel FearLevel = EFearLevel::Calm;

	bool bInDarkness = false;
	float TimeInDarkness = 0.0f;

	/** Seconds since fear last went up; recovery waits for RecoveryDelay. */
	float TimeSinceFearIncrease = 0.0f;

	float MonsterThreat = 0.0f;

	/**
	 * World time of each monster's last sighting spike, for the cooldown. Weak keys: a destroyed monster just becomes
	 * a stale entry, which is removed the next time a sighting is recorded.
	 */
	TMap<TWeakObjectPtr<AActor>, double> LastSightingTimes;

	FTimerHandle UpdateTimer;

	/** Timer callback: darkness check, rise, recovery, smoothing, broadcasts. */
	void UpdateFear();

	/** Recomputes the band from the smoothed fear and broadcasts if it changed. */
	void UpdateFearLevel();

	/** Broadcasts OnFearChanged if the smoothed value moved enough to matter. */
	void BroadcastIfChanged();

	/** Draws the on-screen debug readout when eo.Fear.Debug is on. */
	void DrawDebug() const;
};
