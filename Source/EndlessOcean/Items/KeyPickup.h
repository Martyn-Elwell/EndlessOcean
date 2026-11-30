#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interactable.h"
#include "KeyPickup.generated.h"

class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMeshComponent;

/**
 * A key lying in the level. Interacting puts its KeyTag on the player's UKeyringComponent and removes the pickup.
 * Like AAmmoPickup, it's never held in the hand.
 *
 * Make one Blueprint per key (BP_Key_EngineRoom) or place this class directly and set KeyTag and DisplayName on the
 * instance. New key tags go under "Key" in Project Settings > Gameplay Tags.
 *
 * Placeholder visuals: a small brass-coloured bar, deliberately oversized so it can be found in the dark.
 */
UCLASS(Blueprintable, PrioritizeCategories=(Key), HideCategories=(Replication, Networking, HLOD, Cooking, LOD, DataLayers, WorldPartition, Input))
class ENDLESSOCEAN_API AKeyPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	AKeyPickup();

	/** Which key this is. */
	UFUNCTION(BlueprintPure, Category="Key")
	FGameplayTag GetKeyTag() const { return KeyTag; }

protected:

	virtual void OnConstruction(const FTransform& Transform) override;

	// IInteractable
	virtual bool CanInteract_Implementation(AActor* InteractInstigator) const override;
	virtual void Interact_Implementation(AActor* InteractInstigator) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	/** Physical placeholder mesh; it simulates physics so it can be knocked around. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Which key this is. Doors with a matching RequiredKey open for whoever holds it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(Categories="Key"))
	FGameplayTag KeyTag;

	/** Name used in the prompt, e.g. "Engine room key". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key")
	FText DisplayName;

	/** Placeholder colour. Give different keys different colours to tell them apart before real art exists. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key")
	FLinearColor Color = FLinearColor(0.8f, 0.6f, 0.15f);

	/** One-shot played when picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key")
	TObjectPtr<USoundBase> PickupSound;

private:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};
