#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HeldItem.h"
#include "TorchItem.generated.h"

class UAmmoPouchComponent;
class ULightSourceComponent;
class UMaterialInstanceDynamic;
class USoundBase;
class USpotLightComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTorchEmittingChangedSignature, ATorchItem*, Torch, bool, bEmitting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTorchBatteryChangedSignature, ATorchItem*, Torch, float, NormalizedCharge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTorchReloadChangedSignature, ATorchItem*, Torch, bool, bReloading);

/**
 * A battery torch: the reusable light source, next to the single-use flares.
 *
 * Use (left mouse) switches it on and off. While on, the battery drains. Below LowBatteryThreshold the beam dims,
 * flickers and briefly cuts out, then dies at zero. Reload (R) swaps in a fresh battery from the holder's
 * UAmmoPouchComponent (tag Ammo.Battery) after ReloadTime; the old battery is thrown away.
 *
 * Unlike a lit flare, the torch can be stowed (it switches off). Charge lives on the actor, so a half-used torch keeps
 * its charge in the inventory. Dropped or thrown, it stays on and lights the floor.
 *
 * The beam has a ULightSourceComponent, so the fear meter (and later the monster) see it automatically.
 *
 * Placeholder visuals: a dark cylinder with a wider head, pointing along its local +Z axis. In DA_Torch, set
 * HeldRotationOffset pitch to -90 so it points forward in the hand.
 */
UCLASS(Blueprintable, PrioritizeCategories=(Torch, Item))
class ENDLESSOCEAN_API ATorchItem : public AHeldItem
{
	GENERATED_BODY()

public:

	ATorchItem();

	/** Flips the switch. A torch with a flat battery just clicks. */
	UFUNCTION(BlueprintCallable, Category="Torch")
	void SetSwitchedOn(bool bOn);

	/** True while the switch is on (even if the battery is flat or it's mid-reload). */
	UFUNCTION(BlueprintPure, Category="Torch")
	bool IsSwitchedOn() const { return bSwitchedOn; }

	/** True while the beam is actually shining: switched on, charged, and not reloading. */
	UFUNCTION(BlueprintPure, Category="Torch")
	bool IsEmitting() const { return bSwitchedOn && Charge > 0.0f && !IsReloading(); }

	/** True while a battery swap is in progress. */
	UFUNCTION(BlueprintPure, Category="Torch")
	bool IsReloading() const;

	/** Progress of the current battery swap, 0 to 1 (0 when not reloading). */
	UFUNCTION(BlueprintPure, Category="Torch")
	float GetReloadProgress() const;

	/** Seconds of light left in the current battery. */
	UFUNCTION(BlueprintPure, Category="Torch")
	float GetCharge() const { return Charge; }

	/** Battery charge from 0 to 1. */
	UFUNCTION(BlueprintPure, Category="Torch")
	float GetChargeNormalized() const { return BatteryLife > 0.0f ? Charge / BatteryLife : 0.0f; }

	/** Pouch ammo type this torch takes. */
	UFUNCTION(BlueprintPure, Category="Torch")
	FGameplayTag GetBatteryType() const { return BatteryType; }

	/** Beam turned on or off (switch, flat battery, reload). Future AI can listen for this (the monster noticing light). */
	UPROPERTY(BlueprintAssignable, Category="Torch")
	FTorchEmittingChangedSignature OnEmittingChanged;

	/** Charge changed. Broadcast at most once per whole percent, so listeners aren't flooded while draining. */
	UPROPERTY(BlueprintAssignable, Category="Torch")
	FTorchBatteryChangedSignature OnBatteryChanged;

	/** A battery swap started or finished. */
	UPROPERTY(BlueprintAssignable, Category="Torch")
	FTorchReloadChangedSignature OnReloadChanged;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// AHeldItem
	virtual void UsePrimary_Implementation() override;
	virtual void ReloadPressed_Implementation() override;
	virtual void CancelActions_Implementation() override;
	virtual FText GetInteractionPrompt_Implementation() const override;
	virtual void OnItemLocationUpdated(EHeldItemLocation NewLocation) override;

	/** Editor button: shows or hides the beam so you can tune it in the level without playing. */
	UFUNCTION(CallInEditor, Category="Torch")
	void TogglePreviewLight();

	// --- Components ---

	/** The wider head at the front of the torch. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	/** The beam. Points along the torch's local +Z axis. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USpotLightComponent> Beam;

	/** Lets the lighting system (fear meter, monster) know this beam exists. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<ULightSourceComponent> LightSource;

	// --- Battery ---

	/** Seconds of light from a full battery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(ClampMin=5, ClampMax=1800, UIMax=600, Units="s"))
	float BatteryLife = 180.0f;

	/** Charge in this torch's battery when the level starts. Set lower on placed torches to make them a gamble. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(ClampMin=0, ClampMax=1, UIMin=0, UIMax=1))
	float StartingCharge = 1.0f;

	/** Below this fraction of charge, the beam dims, flickers and cuts out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(ClampMin=0, ClampMax=1, UIMin=0, UIMax=0.5))
	float LowBatteryThreshold = 0.2f;

	/** Brightness, as a fraction of full, when the battery is about to die. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(ClampMin=0, ClampMax=1))
	float DyingIntensityScale = 0.25f;

	/** Pouch ammo type used as batteries. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(Categories="Ammo"))
	FGameplayTag BatteryType;

	/** Seconds to swap the battery. The beam is off meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Battery", meta=(ClampMin=0, ClampMax=10, Units="s"))
	float ReloadTime = 1.5f;

	// --- Light ---

	/** Beam colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light")
	FLinearColor LightColor = FLinearColor(1.0f, 0.92f, 0.78f);

	/** Brightness at full charge, before flicker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light", meta=(ClampMin=0, ClampMax=20000, UIMax=2000, Units="cd"))
	float LightIntensity = 400.0f;

	/** How far the beam reaches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light", meta=(ClampMin=100, ClampMax=10000, UIMax=4000, Units="cm"))
	float LightRadius = 1500.0f;

	/** Half-angle of the bright centre of the beam. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light", meta=(ClampMin=1, ClampMax=80, Units="deg"))
	float InnerConeAngle = 10.0f;

	/** Half-angle of the whole beam, where it fades to nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light", meta=(ClampMin=1, ClampMax=80, Units="deg"))
	float OuterConeAngle = 24.0f;

	/** How often the beam updates (drain, dimming and flicker). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Light", meta=(ClampMin=0.01, ClampMax=0.25, Units="s"))
	float LightUpdateInterval = 0.033f;

	// --- Flicker (low battery only) ---

	/** Flicker strength at the very end of the battery, as a fraction of intensity. Grows from 0 at LowBatteryThreshold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Flicker", meta=(ClampMin=0, ClampMax=1))
	float FlickerAmount = 0.5f;

	/** Flicker speed. Higher is more erratic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Flicker", meta=(ClampMin=0.1, ClampMax=50))
	float FlickerSpeed = 12.0f;

	/** Chance per second of the beam cutting out briefly, at the very end of the battery. Grows from 0 at LowBatteryThreshold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Flicker", meta=(ClampMin=0, ClampMax=10))
	float CutoutsPerSecond = 1.0f;

	/** Shortest and longest cutout. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Flicker", meta=(Units="s"))
	FFloatInterval CutoutDuration = FFloatInterval(0.05f, 0.3f);

	// --- Look (placeholder primitives) ---

	/** Body colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Look")
	FLinearColor BodyColor = FLinearColor(0.05f, 0.05f, 0.06f);

	/** Head colour while the beam is off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Look")
	FLinearColor HeadOffColor = FLinearColor(0.2f, 0.2f, 0.18f);

	/** Head colour while the beam is on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Look")
	FLinearColor HeadOnColor = FLinearColor(1.0f, 0.95f, 0.7f);

	// --- Sound ---

	/** One-shot click when switched on or off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Sound")
	TObjectPtr<USoundBase> SwitchSound;

	/** One-shot when the battery dies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Sound")
	TObjectPtr<USoundBase> BatteryDeadSound;

	/** One-shot when a battery swap starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Torch|Sound")
	TObjectPtr<USoundBase> ReloadSound;

private:

	bool bSwitchedOn = false;

	/** True while a battery swap is in progress. */
	bool bReloading = false;

	/** Seconds of light left. */
	float Charge = 0.0f;

	/** Seconds left of the current low-battery cutout (0 = beam not cut out). */
	float CutoutRemaining = 0.0f;

	/** Last whole percent broadcast through OnBatteryChanged, to throttle it. */
	int32 LastBroadcastPercent = INDEX_NONE;

	/** Whether the beam was emitting at the last check, to broadcast OnEmittingChanged only on changes. */
	bool bWasEmitting = false;

	/** Repeating timer for drain, dimming and flicker. Only runs while emitting. */
	FTimerHandle LightUpdateTimer;

	/** One-shot timer for the battery swap. */
	FTimerHandle ReloadTimer;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeadMaterial;

	/** Timer callback: drains the battery and updates the beam. */
	void UpdateLight();

	/** Sets the beam brightness from the charge: dimming, flicker and cutouts when the battery is low. Doesn't drain. */
	void ApplyBeamIntensity();

	/** Starts or stops the beam (light, head colour, update timer) to match IsEmitting, and broadcasts changes. */
	void RefreshEmitting();

	/** Reload timer callback: takes a battery from the pouch and fills the torch. */
	void FinishReload();

	/** Stops a battery swap in progress without using a battery. */
	void CancelReload();

	/** Sets the charge and broadcasts OnBatteryChanged if the whole percent changed. */
	void SetCharge(float NewCharge);

	/** The holder's ammo pouch, if the torch is in a hand. */
	UAmmoPouchComponent* GetHolderPouch() const;

	void PlaySound(USoundBase* Sound) const;
};
