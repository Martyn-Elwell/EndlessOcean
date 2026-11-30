#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LightSourceComponent.generated.h"

class ULightComponent;

/**
 * Marks a light as one that "counts" for gameplay: the fear meter's darkness check and, later, the monster asking
 * whether the player is standing in light. Add it to flares, torches and ship lamps.
 *
 * It doesn't track any on/off state itself. It reads a ULightComponent on the same actor, so a burnt-out flare or a
 * flat torch simply reads as "not lit" without the item having to tell anybody. That keeps items and the fear system
 * decoupled.
 *
 * Unity comparison: a marker MonoBehaviour that registers itself with a manager in OnEnable and unregisters in
 * OnDisable. Here the manager is ULightingSubsystem and registration happens in BeginPlay/EndPlay.
 */
UCLASS(ClassGroup=(EndlessOcean), PrioritizeCategories=(LightSource), meta=(BlueprintSpawnableComponent))
class ENDLESSOCEAN_API ULightSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	ULightSourceComponent();

	/** The light this component watches: the one named by LightComponentName, or the first light on the actor. */
	UFUNCTION(BlueprintPure, Category="LightSource")
	ULightComponent* GetLight() const;

	/** True while the watched light is on: visible, bright enough, and its actor isn't hidden (e.g. stowed). */
	UFUNCTION(BlueprintPure, Category="LightSource")
	bool IsEmitting() const;

	/** Distance (from the light) within which a point counts as lit. Attenuation radius times LitRadiusScale. */
	UFUNCTION(BlueprintPure, Category="LightSource")
	float GetLitRadius() const;

	/**
	 * True if WorldLocation is inside this light's lit range (and its cone, for spot lights). Does not check line of
	 * sight; ULightingSubsystem does that, because it needs to know what to ignore.
	 */
	bool IsLocationInRange(const FVector& WorldLocation) const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Name of the light component to watch (as shown in the Components panel). Leave empty to use the first light
	 * component found on the actor, which is right for every item with a single light.
	 */
	UPROPERTY(EditAnywhere, Category="LightSource")
	FName LightComponentName;

	/**
	 * Fraction of the light's attenuation radius that counts as "lit". A light's edge is very dim, so standing at the
	 * very edge of its radius shouldn't feel safe.
	 */
	UPROPERTY(EditAnywhere, Category="LightSource", meta=(ClampMin=0.05, ClampMax=1, UIMin=0.1, UIMax=1))
	float LitRadiusScale = 0.6f;

	/** Below this intensity the light counts as off (a dying torch flickering near zero). In the light's own units. */
	UPROPERTY(EditAnywhere, Category="LightSource", meta=(ClampMin=0, ClampMax=100))
	float MinIntensity = 1.0f;

private:

	/** Cached light; found on first use. Weak because the actor owns it, not us. */
	mutable TWeakObjectPtr<ULightComponent> CachedLight;
};
