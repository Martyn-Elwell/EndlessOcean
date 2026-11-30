#include "KeyringComponent.h"

UKeyringComponent::UKeyringComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UKeyringComponent::BeginPlay()
{
	Super::BeginPlay();

	for (const FGameplayTag& Key : StartingKeys)
	{
		AddKey(Key);
	}
}

bool UKeyringComponent::HasKey(FGameplayTag Key) const
{
	// HasTagExact: holding Key.EngineRoom must not open a door asking for "Key" or Key.EngineRoom.Locker.
	return !Key.IsValid() || Keys.HasTagExact(Key);
}

bool UKeyringComponent::AddKey(FGameplayTag Key)
{
	if (!Key.IsValid() || Keys.HasTagExact(Key))
	{
		return false;
	}

	Keys.AddTag(Key);
	OnKeysChanged.Broadcast(Key, true);
	return true;
}

bool UKeyringComponent::RemoveKey(FGameplayTag Key)
{
	if (!Keys.RemoveTag(Key))
	{
		return false;
	}

	OnKeysChanged.Broadcast(Key, false);
	return true;
}
