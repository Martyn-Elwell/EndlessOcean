#include "KeyPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "ItemTags.h"
#include "KeyringComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "KeyPickup"

AKeyPickup::AKeyPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// The engine cube is 100 cm; this makes an 8 x 3 x 1 cm bar.
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetRelativeScale3D(FVector(0.08f, 0.03f, 0.01f));
	Mesh->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Mesh->SetSimulatePhysics(true);
	Mesh->BodyInstance.bUseCCD = true;
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}

	KeyTag = EndlessOceanTags::Key_Test;
	DisplayName = LOCTEXT("DefaultName", "Test key");
}

void AKeyPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Material = Mesh->CreateDynamicMaterialInstance(0);
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

bool AKeyPickup::CanInteract_Implementation(AActor* InteractInstigator) const
{
	return KeyTag.IsValid() && InteractInstigator && InteractInstigator->FindComponentByClass<UKeyringComponent>() != nullptr;
}

void AKeyPickup::Interact_Implementation(AActor* InteractInstigator)
{
	UKeyringComponent* Keyring = InteractInstigator ? InteractInstigator->FindComponentByClass<UKeyringComponent>() : nullptr;
	if (!Keyring)
	{
		return;
	}

	// Already having the key still removes the duplicate, so the level doesn't keep a pickup that does nothing.
	Keyring->AddKey(KeyTag);

	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	Destroy();
}

FText AKeyPickup::GetInteractionPrompt_Implementation() const
{
	return FText::Format(LOCTEXT("PickUp", "Pick up {0}"), DisplayName);
}

#undef LOCTEXT_NAMESPACE
