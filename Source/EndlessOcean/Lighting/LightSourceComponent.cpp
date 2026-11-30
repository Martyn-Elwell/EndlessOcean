#include "LightSourceComponent.h"

#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "LightingSubsystem.h"

ULightSourceComponent::ULightSourceComponent()
{
	// Pure data plus a registration; it never needs to tick.
	PrimaryComponentTick.bCanEverTick = false;
}

void ULightSourceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ULightingSubsystem* Lighting = UWorld::GetSubsystem<ULightingSubsystem>(GetWorld()))
	{
		Lighting->RegisterLightSource(this);
	}
}

void ULightSourceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ULightingSubsystem* Lighting = UWorld::GetSubsystem<ULightingSubsystem>(GetWorld()))
	{
		Lighting->UnregisterLightSource(this);
	}

	Super::EndPlay(EndPlayReason);
}

ULightComponent* ULightSourceComponent::GetLight() const
{
	if (ULightComponent* Light = CachedLight.Get())
	{
		return Light;
	}

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// TInlineComponentArray keeps the first few results on the stack, so this search doesn't allocate.
	TInlineComponentArray<ULightComponent*> Lights(Owner);
	for (ULightComponent* Light : Lights)
	{
		if (LightComponentName.IsNone() || Light->GetFName() == LightComponentName)
		{
			CachedLight = Light;
			return Light;
		}
	}
	return nullptr;
}

bool ULightSourceComponent::IsEmitting() const
{
	const ULightComponent* Light = GetLight();
	const AActor* Owner = GetOwner();
	return Light && Owner
		&& !Owner->IsHidden()
		&& Light->IsVisible()
		&& Light->Intensity >= MinIntensity;
}

float ULightSourceComponent::GetLitRadius() const
{
	// Only local lights (point, spot, rect) have a radius. A directional light on this component would light
	// everything, which isn't what this system is for, so it reports 0 and never counts.
	const ULocalLightComponent* LocalLight = Cast<ULocalLightComponent>(GetLight());
	return LocalLight ? LocalLight->AttenuationRadius * LitRadiusScale : 0.0f;
}

bool ULightSourceComponent::IsLocationInRange(const FVector& WorldLocation) const
{
	const ULightComponent* Light = GetLight();
	if (!Light)
	{
		return false;
	}

	const FVector LightLocation = Light->GetComponentLocation();
	const float Radius = GetLitRadius();
	if (FVector::DistSquared(LightLocation, WorldLocation) > FMath::Square(Radius))
	{
		return false;
	}

	// Spot lights only light their cone. The cone angle is a half-angle in degrees, measured from the light's forward axis.
	if (const USpotLightComponent* Spot = Cast<USpotLightComponent>(Light))
	{
		const FVector ToTarget = (WorldLocation - LightLocation).GetSafeNormal();
		const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(Spot->OuterConeAngle));
		return FVector::DotProduct(Spot->GetForwardVector(), ToTarget) >= CosHalfAngle;
	}

	return true;
}
