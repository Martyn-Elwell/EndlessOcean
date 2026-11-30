#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "KeyringComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKeyringChangedSignature, FGameplayTag, Key, bool, bAdded);

/**
 * The keys the player has collected, as gameplay tags (Key.EngineRoom, Key.Test, ...). Keys don't take inventory
 * slots: a ship worker has a keyring, and three slots are precious.
 *
 * Doors (AOpenableActor) ask HasKey when the player tries a locked one. Anything else can too (a locker, an exit).
 *
 * A FGameplayTagContainer is a small, fast set of tags. Unity comparison: a HashSet<string>, except the strings are
 * registered tags you pick from a dropdown, and "Key" matches all of its children if you ask with HasTag.
 */
UCLASS(ClassGroup=(EndlessOcean), PrioritizeCategories=(Keyring), meta=(BlueprintSpawnableComponent))
class ENDLESSOCEAN_API UKeyringComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UKeyringComponent();

	/** True if the exact key is on the ring. An empty tag means "no key needed" and is always true. */
	UFUNCTION(BlueprintPure, Category="Keyring")
	bool HasKey(UPARAM(meta=(Categories="Key")) FGameplayTag Key) const;

	/** Adds a key. Returns false if it was already on the ring (or the tag is empty). */
	UFUNCTION(BlueprintCallable, Category="Keyring")
	bool AddKey(UPARAM(meta=(Categories="Key")) FGameplayTag Key);

	/** Removes a key (a door that consumes it). Returns false if it wasn't on the ring. */
	UFUNCTION(BlueprintCallable, Category="Keyring")
	bool RemoveKey(UPARAM(meta=(Categories="Key")) FGameplayTag Key);

	/** All keys on the ring. */
	UFUNCTION(BlueprintPure, Category="Keyring")
	const FGameplayTagContainer& GetKeys() const { return Keys; }

	/** A key was added (bAdded) or removed. */
	UPROPERTY(BlueprintAssignable, Category="Keyring")
	FKeyringChangedSignature OnKeysChanged;

protected:

	/** Keys the player starts with. Handy for testing a locked area without fetching its key. */
	UPROPERTY(EditAnywhere, Category="Keyring", meta=(Categories="Key"))
	FGameplayTagContainer StartingKeys;

	virtual void BeginPlay() override;

private:

	/** Keys currently held. Visible in the Details panel during play for debugging. */
	UPROPERTY(VisibleInstanceOnly, Category="Keyring")
	FGameplayTagContainer Keys;
};
