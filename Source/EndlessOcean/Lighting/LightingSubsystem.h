#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightingSubsystem.generated.h"

class ULightSourceComponent;

/**
 * Answers "is this spot lit?" for gameplay. Every ULightSourceComponent registers here, and anything can ask
 * IsActorLit or IsLocationLit: the fear meter today, the monster AI later.
 *
 * A UWorldSubsystem is created automatically with each world and destroyed with it, so there's exactly one per
 * level and nobody has to place it. Get it from anywhere with UWorld::GetSubsystem<ULightingSubsystem>(World).
 * Unity comparison: a singleton manager, but without the "find or create the GameObject" boilerplate, and it can't
 * leak between scenes because its lifetime is the world's.
 *
 * Lit means: within a registered light's lit radius (and cone, for spot lights), with nothing blocking the line
 * from the light to the point (a visibility trace). It's a gameplay approximation, not a brightness measurement,
 * which keeps it cheap and predictable for level designers.
 */
UCLASS()
class ENDLESSOCEAN_API ULightingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Called by ULightSourceComponent::BeginPlay. */
	void RegisterLightSource(ULightSourceComponent* Source);

	/** Called by ULightSourceComponent::EndPlay. */
	void UnregisterLightSource(ULightSourceComponent* Source);

	/**
	 * True if the actor is lit: it carries a light that's on (a held torch or flare, i.e. one attached to it), or its
	 * centre or eyes are lit by any registered light with a clear line of sight.
	 */
	UFUNCTION(BlueprintPure, Category="Lighting")
	bool IsActorLit(const AActor* Actor) const;

	/** True if the point is lit by any registered light with a clear line of sight. IgnoreActor is skipped by the trace. */
	UFUNCTION(BlueprintPure, Category="Lighting")
	bool IsLocationLit(const FVector& Location, const AActor* IgnoreActor = nullptr) const;

	/** All registered light sources that are currently on. */
	UFUNCTION(BlueprintPure, Category="Lighting")
	TArray<ULightSourceComponent*> GetActiveLightSources() const;

protected:

	/** Only real game worlds (and Play In Editor) need this; editor preview worlds don't. */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	/**
	 * Registered sources. Weak pointers because the components belong to their actors: if one is destroyed without
	 * EndPlay (rare, but possible during level streaming), the entry just goes stale and is skipped.
	 */
	TArray<TWeakObjectPtr<ULightSourceComponent>> LightSources;

	/** True if Source lights Location with nothing in between. */
	bool DoesSourceLight(const ULightSourceComponent& Source, const FVector& Location, const AActor* IgnoreActor) const;
};
