#include "TorchItem.h"

#include "AmmoPouchComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ItemHolderComponent.h"
#include "ItemTags.h"
#include "Kismet/GameplayStatics.h"
#include "LightSourceComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "TorchItem"

namespace TorchItem
{
	/** Vector parameter exposed by the engine's BasicShapeMaterial. */
	static const FName ColorParam(TEXT("Color"));
}

ATorchItem::ATorchItem()
{
	// Placeholder engine shapes, loaded the same way as the flare's (see AFlareItem's constructor for why that's fine here).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// The engine cylinder is 100 x 100 cm; this makes a ~3.5 x 20 cm body. Child offsets below are in unscaled
	// cylinder space (the top face is at Z = 50).
	Mesh->SetRelativeScale3D(FVector(0.035f, 0.035f, 0.2f));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(Mesh);
	HeadMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 42.0f));
	HeadMesh->SetRelativeScale3D(FVector(1.5f, 1.5f, 0.25f));
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCastShadow(false);
	if (CylinderMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		HeadMesh->SetMaterial(0, ShapeMaterial.Object);
	}

	// Spot lights shine along their local +X. Pitching up 90 degrees points the beam out of the head (+Z).
	// The light sits just past the head so the torch's own body never shadows its beam.
	Beam = CreateDefaultSubobject<USpotLightComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Mesh);
	Beam->SetRelativeLocation(FVector(0.0f, 0.0f, 56.0f));
	Beam->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Beam->SetIntensityUnits(ELightUnits::Candelas);
	Beam->SetVisibility(false);
	Beam->SetCastShadows(true);

	LightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("LightSource"));

	BatteryType = EndlessOceanTags::Ammo_Battery;
}

void ATorchItem::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Runs in the editor too, so tuning shows up without playing.
	Beam->SetLightColor(LightColor);
	Beam->SetIntensity(LightIntensity);
	Beam->SetAttenuationRadius(LightRadius);
	Beam->SetInnerConeAngle(FMath::Min(InnerConeAngle, OuterConeAngle));
	Beam->SetOuterConeAngle(OuterConeAngle);

	BodyMaterial = Mesh->CreateDynamicMaterialInstance(0);
	HeadMaterial = HeadMesh->CreateDynamicMaterialInstance(0);
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TorchItem::ColorParam, BodyColor);
	}
	if (HeadMaterial)
	{
		HeadMaterial->SetVectorParameterValue(TorchItem::ColorParam, HeadOffColor);
	}
}

void ATorchItem::BeginPlay()
{
	Super::BeginPlay();

	SetCharge(BatteryLife * StartingCharge);
	RefreshEmitting();
}

void ATorchItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(LightUpdateTimer);
	Timers.ClearTimer(ReloadTimer);
	Super::EndPlay(EndPlayReason);
}

void ATorchItem::SetSwitchedOn(bool bOn)
{
	if (bSwitchedOn == bOn)
	{
		return;
	}

	bSwitchedOn = bOn;
	PlaySound(SwitchSound);
	RefreshEmitting();
}

bool ATorchItem::IsReloading() const
{
	// A flag rather than asking the timer manager: inside the timer's own callback the timer still counts as active.
	return bReloading;
}

float ATorchItem::GetReloadProgress() const
{
	if (!IsReloading() || ReloadTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(GetWorld()->GetTimerManager().GetTimerElapsed(ReloadTimer) / ReloadTime, 0.0f, 1.0f);
}

void ATorchItem::UsePrimary_Implementation()
{
	SetSwitchedOn(!bSwitchedOn);
}

void ATorchItem::ReloadPressed_Implementation()
{
	// Nothing to do if already reloading or full; and don't start a swap we can't finish.
	const UAmmoPouchComponent* Pouch = GetHolderPouch();
	if (IsReloading() || Charge >= BatteryLife || !Pouch || Pouch->GetCount(BatteryType) <= 0)
	{
		return;
	}

	PlaySound(ReloadSound);

	// A zero ReloadTime still goes through the timer path (one frame), so there's only one way a reload completes.
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &ATorchItem::FinishReload, FMath::Max(ReloadTime, KINDA_SMALL_NUMBER), false);
	bReloading = true;
	OnReloadChanged.Broadcast(this, true);
	RefreshEmitting();
}

void ATorchItem::FinishReload()
{
	bReloading = false;

	// The battery is taken at the end, not the start: a swap that's interrupted costs nothing.
	UAmmoPouchComponent* Pouch = GetHolderPouch();
	if (Pouch && Pouch->TryTake(BatteryType, 1))
	{
		SetCharge(BatteryLife);
	}

	OnReloadChanged.Broadcast(this, false);
	RefreshEmitting();
}

void ATorchItem::CancelReload()
{
	if (IsReloading())
	{
		bReloading = false;
		GetWorld()->GetTimerManager().ClearTimer(ReloadTimer);
		OnReloadChanged.Broadcast(this, false);
		RefreshEmitting();
	}
}

void ATorchItem::CancelActions_Implementation()
{
	CancelReload();
}

FText ATorchItem::GetInteractionPrompt_Implementation() const
{
	if (IsEmitting())
	{
		return FText::Format(LOCTEXT("PickUpOn", "Pick up {0} (on)"), GetDisplayName());
	}
	return Super::GetInteractionPrompt_Implementation();
}

void ATorchItem::OnItemLocationUpdated(EHeldItemLocation NewLocation)
{
	Super::OnItemLocationUpdated(NewLocation);

	if (NewLocation != EHeldItemLocation::Held)
	{
		// Leaving the hand ends a battery swap (you can't change batteries in your pocket or on the floor).
		CancelReload();
	}

	if (NewLocation == EHeldItemLocation::Stowed)
	{
		// Pocketed torches switch off rather than silently draining.
		SetSwitchedOn(false);
	}
}

void ATorchItem::TogglePreviewLight()
{
	Beam->SetIntensity(LightIntensity);
	Beam->SetVisibility(!Beam->IsVisible());
}

void ATorchItem::RefreshEmitting()
{
	const bool bEmitting = IsEmitting();

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (bEmitting)
	{
		if (!Timers.IsTimerActive(LightUpdateTimer))
		{
			Timers.SetTimer(LightUpdateTimer, this, &ATorchItem::UpdateLight, LightUpdateInterval, true);
		}
		Beam->SetVisibility(true);
		ApplyBeamIntensity();
	}
	else
	{
		Timers.ClearTimer(LightUpdateTimer);
		Beam->SetVisibility(false);
		CutoutRemaining = 0.0f;
	}

	if (HeadMaterial)
	{
		HeadMaterial->SetVectorParameterValue(TorchItem::ColorParam, bEmitting ? HeadOnColor : HeadOffColor);
	}

	if (bEmitting != bWasEmitting)
	{
		bWasEmitting = bEmitting;
		OnEmittingChanged.Broadcast(this, bEmitting);
	}
}

void ATorchItem::UpdateLight()
{
	// The timer fires every LightUpdateInterval of game time (and pauses with the game), so that's how much to drain.
	SetCharge(Charge - LightUpdateInterval);

	if (Charge <= 0.0f)
	{
		PlaySound(BatteryDeadSound);
		RefreshEmitting(); // now dark; the switch stays on, so a fresh battery lights it straight away
		return;
	}

	ApplyBeamIntensity();
}

void ATorchItem::ApplyBeamIntensity()
{
	const float ChargeAlpha = GetChargeNormalized();

	// 0 while the battery is healthy, rising to 1 as it dies.
	const float Dying = LowBatteryThreshold > 0.0f ? FMath::Clamp(1.0f - ChargeAlpha / LowBatteryThreshold, 0.0f, 1.0f) : 0.0f;

	float Intensity = LightIntensity * FMath::Lerp(1.0f, DyingIntensityScale, Dying);

	if (Dying > 0.0f)
	{
		// Smooth, irregular flicker from Perlin noise (random values each update would just strobe).
		const float Noise = FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * FlickerSpeed);
		Intensity *= FMath::Max(1.0f + Noise * FlickerAmount * Dying, 0.0f);

		// Occasional full cutouts. The chance per update is the rate per second times the update interval.
		if (CutoutRemaining > 0.0f)
		{
			CutoutRemaining -= LightUpdateInterval;
			Intensity = 0.0f;
		}
		else if (FMath::FRand() < CutoutsPerSecond * Dying * LightUpdateInterval)
		{
			CutoutRemaining = FMath::RandRange(CutoutDuration.Min, CutoutDuration.Max);
			Intensity = 0.0f;
		}
	}

	Beam->SetIntensity(Intensity);
}

void ATorchItem::SetCharge(float NewCharge)
{
	Charge = FMath::Clamp(NewCharge, 0.0f, BatteryLife);

	const int32 Percent = FMath::CeilToInt32(GetChargeNormalized() * 100.0f);
	if (Percent != LastBroadcastPercent)
	{
		LastBroadcastPercent = Percent;
		OnBatteryChanged.Broadcast(this, GetChargeNormalized());
	}
}

UAmmoPouchComponent* ATorchItem::GetHolderPouch() const
{
	const UItemHolderComponent* CurrentHolder = GetHolder();
	const AActor* HolderOwner = CurrentHolder ? CurrentHolder->GetOwner() : nullptr;
	return HolderOwner ? HolderOwner->FindComponentByClass<UAmmoPouchComponent>() : nullptr;
}

void ATorchItem::PlaySound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
	}
}

#undef LOCTEXT_NAMESPACE
