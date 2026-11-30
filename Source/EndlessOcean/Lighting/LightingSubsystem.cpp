#include "LightingSubsystem.h"

#include "Components/LightComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "LightSourceComponent.h"

namespace LightingSubsystem
{
	/** "eo.Lighting.Debug 1" draws each active light's lit radius and the line-of-sight traces of every query. */
	static TAutoConsoleVariable<bool> CVarDebug(
		TEXT("eo.Lighting.Debug"),
		false,
		TEXT("Draw gameplay light ranges and lit checks (yellow = light range, green = lit, red = blocked)."),
		ECVF_Cheat);

	/** Debug shapes live just longer than the fear meter's 0.1 s update, so they don't flicker. */
	static constexpr float DebugDrawTime = 0.12f;
}

bool ULightingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULightingSubsystem::RegisterLightSource(ULightSourceComponent* Source)
{
	if (Source)
	{
		LightSources.AddUnique(Source);
	}
}

void ULightingSubsystem::UnregisterLightSource(ULightSourceComponent* Source)
{
	// RemoveSwap is O(1): order doesn't matter here, so there's no need to shift the rest of the array down.
	LightSources.RemoveSwap(Source);
}

TArray<ULightSourceComponent*> ULightingSubsystem::GetActiveLightSources() const
{
	TArray<ULightSourceComponent*> Result;
	for (const TWeakObjectPtr<ULightSourceComponent>& Weak : LightSources)
	{
		ULightSourceComponent* Source = Weak.Get();
		if (Source && Source->IsEmitting())
		{
			Result.Add(Source);
		}
	}
	return Result;
}

bool ULightingSubsystem::IsActorLit(const AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Test the eyes as well as the centre, so leaning into a pool of light (or crouching under a lamp) counts.
	FVector EyeLocation;
	FRotator EyeRotation;
	Actor->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const FVector CentreLocation = Actor->GetActorLocation();

	for (const TWeakObjectPtr<ULightSourceComponent>& Weak : LightSources)
	{
		const ULightSourceComponent* Source = Weak.Get();
		if (!Source || !Source->IsEmitting())
		{
			continue;
		}

		// A light you're carrying always counts: a torch's cone points away from you, but you can see.
		const AActor* SourceOwner = Source->GetOwner();
		if (SourceOwner == Actor || SourceOwner->IsAttachedTo(Actor))
		{
			return true;
		}

		if (DoesSourceLight(*Source, EyeLocation, Actor) || DoesSourceLight(*Source, CentreLocation, Actor))
		{
			return true;
		}
	}
	return false;
}

bool ULightingSubsystem::IsLocationLit(const FVector& Location, const AActor* IgnoreActor) const
{
	for (const TWeakObjectPtr<ULightSourceComponent>& Weak : LightSources)
	{
		const ULightSourceComponent* Source = Weak.Get();
		if (Source && Source->IsEmitting() && DoesSourceLight(*Source, Location, IgnoreActor))
		{
			return true;
		}
	}
	return false;
}

bool ULightingSubsystem::DoesSourceLight(const ULightSourceComponent& Source, const FVector& Location, const AActor* IgnoreActor) const
{
	const UWorld* World = GetWorld();
	const ULightComponent* Light = Source.GetLight();
#if ENABLE_DRAW_DEBUG
	const bool bDebug = LightingSubsystem::CVarDebug.GetValueOnGameThread();
#endif

	if (!World || !Light)
	{
		return false;
	}

	const FVector LightLocation = Light->GetComponentLocation();

#if ENABLE_DRAW_DEBUG
	if (bDebug)
	{
		DrawDebugSphere(World, LightLocation, Source.GetLitRadius(), 16, FColor::Yellow, false, LightingSubsystem::DebugDrawTime);
	}
#endif

	// The cheap distance and cone test first; the trace only runs for lights that are close enough to matter.
	if (!Source.IsLocationInRange(Location))
	{
		return false;
	}

	// SCENE_QUERY_STAT names the trace for Unreal Insights, so its cost shows up under a readable name when profiling.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LightingLineOfSight), false);
	Params.AddIgnoredActor(Source.GetOwner());
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}

	const bool bBlocked = World->LineTraceTestByChannel(LightLocation, Location, ECC_Visibility, Params);

#if ENABLE_DRAW_DEBUG
	if (bDebug)
	{
		DrawDebugLine(World, LightLocation, Location, bBlocked ? FColor::Red : FColor::Green, false, LightingSubsystem::DebugDrawTime);
	}
#endif

	return !bBlocked;
}
