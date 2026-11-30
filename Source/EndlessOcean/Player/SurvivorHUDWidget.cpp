#include "SurvivorHUDWidget.h"

#include "AmmoPouchComponent.h"
#include "BreathComponent.h"
#include "Engine/World.h"
#include "FirearmItem.h"
#include "GameFramework/Pawn.h"
#include "HeldItem.h"
#include "InteractionComponent.h"
#include "InventoryComponent.h"
#include "ItemHolderComponent.h"
#include "StaminaComponent.h"
#include "TimerManager.h"
#include "TorchItem.h"

void USurvivorHUDWidget::ObservePawn(APawn* Pawn)
{
	StopObserving();

	if (!Pawn)
	{
		return;
	}

	Stamina = Pawn->FindComponentByClass<UStaminaComponent>();
	Interaction = Pawn->FindComponentByClass<UInteractionComponent>();
	ItemHolder = Pawn->FindComponentByClass<UItemHolderComponent>();
	Inventory = Pawn->FindComponentByClass<UInventoryComponent>();

	if (UStaminaComponent* StaminaComp = Stamina.Get())
	{
		StaminaComp->OnStaminaChanged.AddDynamic(this, &USurvivorHUDWidget::HandleStaminaChanged);
		StaminaComp->OnExhaustedChanged.AddDynamic(this, &USurvivorHUDWidget::HandleExhaustedChanged);
		HandleStaminaChanged(StaminaComp->GetStaminaNormalized());
		HandleExhaustedChanged(StaminaComp->IsExhausted());
	}

	if (UInteractionComponent* InteractionComp = Interaction.Get())
	{
		InteractionComp->OnFocusChanged.AddDynamic(this, &USurvivorHUDWidget::HandleFocusChanged);
		HandleFocusChanged(InteractionComp->GetFocusedActor(), nullptr);
	}

	if (UItemHolderComponent* HolderComp = ItemHolder.Get())
	{
		HolderComp->OnHeldItemChanged.AddDynamic(this, &USurvivorHUDWidget::HandleHeldItemChanged);
		HandleHeldItemChanged(HolderComp->GetHeldItem(), nullptr);
	}

	if (UInventoryComponent* InventoryComp = Inventory.Get())
	{
		InventoryComp->OnInventoryChanged.AddDynamic(this, &USurvivorHUDWidget::HandleInventoryChanged);
		HandleInventoryChanged();
	}

	AmmoPouch = Pawn->FindComponentByClass<UAmmoPouchComponent>();
	if (UAmmoPouchComponent* Pouch = AmmoPouch.Get())
	{
		Pouch->OnAmmoChanged.AddDynamic(this, &USurvivorHUDWidget::HandlePouchChanged);
		RefreshWeaponAmmo();
		RefreshTorchStatus();
	}

	Breath = Pawn->FindComponentByClass<UBreathComponent>();
	if (UBreathComponent* BreathComp = Breath.Get())
	{
		BreathComp->OnBreathChanged.AddDynamic(this, &USurvivorHUDWidget::HandleBreathChanged);
		BreathComp->OnSubmergedChanged.AddDynamic(this, &USurvivorHUDWidget::HandleSubmergedChanged);
		HandleBreathChanged(BreathComp->GetBreathNormalized());
	}
}

void USurvivorHUDWidget::HandleBreathChanged(float NormalizedBreath)
{
	const UBreathComponent* BreathComp = Breath.Get();
	const bool bVisible = BreathComp && (BreathComp->IsSubmerged() || NormalizedBreath < 1.0f);
	OnBreathChanged(NormalizedBreath, bVisible);
}

void USurvivorHUDWidget::HandleSubmergedChanged(bool bSubmerged)
{
	if (const UBreathComponent* BreathComp = Breath.Get())
	{
		HandleBreathChanged(BreathComp->GetBreathNormalized());
	}
}

void USurvivorHUDWidget::NativeDestruct()
{
	StopObserving();
	Super::NativeDestruct();
}

void USurvivorHUDWidget::StopObserving()
{
	// RemoveDynamic needs the same object + function that AddDynamic used; safe to call even if never bound.
	if (UStaminaComponent* StaminaComp = Stamina.Get())
	{
		StaminaComp->OnStaminaChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleStaminaChanged);
		StaminaComp->OnExhaustedChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleExhaustedChanged);
	}
	if (UInteractionComponent* InteractionComp = Interaction.Get())
	{
		InteractionComp->OnFocusChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleFocusChanged);
	}
	if (UItemHolderComponent* HolderComp = ItemHolder.Get())
	{
		HolderComp->OnHeldItemChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleHeldItemChanged);
	}
	if (UInventoryComponent* InventoryComp = Inventory.Get())
	{
		InventoryComp->OnInventoryChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleInventoryChanged);
	}
	if (AFlareItem* Flare = WatchedFlare.Get())
	{
		Flare->OnFlareStateChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleFlareStateChanged);
	}
	if (UBreathComponent* BreathComp = Breath.Get())
	{
		BreathComp->OnBreathChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleBreathChanged);
		BreathComp->OnSubmergedChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleSubmergedChanged);
	}
	if (UAmmoPouchComponent* Pouch = AmmoPouch.Get())
	{
		Pouch->OnAmmoChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandlePouchChanged);
	}
	WatchFirearm(nullptr);
	WatchTorch(nullptr);

	Breath.Reset();
	AmmoPouch.Reset();
	Stamina.Reset();
	Interaction.Reset();
	ItemHolder.Reset();
	Inventory.Reset();
	WatchedFlare.Reset();

	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlareTimer);
		World->GetTimerManager().ClearTimer(WeaponTimer);
	}
}

void USurvivorHUDWidget::WatchFirearm(AHeldItem* Item)
{
	if (AFirearmItem* Old = WatchedFirearm.Get())
	{
		Old->OnAmmoChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleFirearmAmmoChanged);
	}

	WatchedFirearm = Cast<AFirearmItem>(Item);

	UWorld* World = GetWorld();
	if (AFirearmItem* Firearm = WatchedFirearm.Get())
	{
		Firearm->OnAmmoChanged.AddDynamic(this, &USurvivorHUDWidget::HandleFirearmAmmoChanged);
		if (World)
		{
			World->GetTimerManager().SetTimer(WeaponTimer, this, &USurvivorHUDWidget::UpdateWeaponStatus, WeaponStatusInterval, true);
		}
		UpdateWeaponStatus();
	}
	else
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(WeaponTimer);
		}
		OnWeaponStatus(false, 0.0f, 0.0f, false, 0.0f);
	}

	RefreshWeaponAmmo();
}

void USurvivorHUDWidget::RefreshWeaponAmmo()
{
	const AFirearmItem* Firearm = WatchedFirearm.Get();
	if (!Firearm)
	{
		OnWeaponAmmoChanged(false, 0, 0, 0);
		return;
	}

	const UAmmoPouchComponent* Pouch = AmmoPouch.Get();
	const int32 Spare = Pouch ? Pouch->GetCount(Firearm->GetAmmoType()) : 0;
	OnWeaponAmmoChanged(true, Firearm->GetLoadedRounds(), Firearm->GetCapacity(), Spare);
}

void USurvivorHUDWidget::HandleFirearmAmmoChanged(AFirearmItem* Firearm, int32 LoadedRounds, int32 Capacity)
{
	RefreshWeaponAmmo();
}

void USurvivorHUDWidget::HandlePouchChanged(FGameplayTag AmmoType, int32 NewCount)
{
	RefreshWeaponAmmo();
	RefreshTorchStatus();
}

void USurvivorHUDWidget::WatchTorch(AHeldItem* Item)
{
	if (ATorchItem* Old = WatchedTorch.Get())
	{
		Old->OnEmittingChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleTorchFlagChanged);
		Old->OnReloadChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleTorchFlagChanged);
		Old->OnBatteryChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleTorchBatteryChanged);
	}

	WatchedTorch = Cast<ATorchItem>(Item);

	if (ATorchItem* Torch = WatchedTorch.Get())
	{
		// One handler serves two delegates with the same signature: it only needs to know "something changed".
		Torch->OnEmittingChanged.AddDynamic(this, &USurvivorHUDWidget::HandleTorchFlagChanged);
		Torch->OnReloadChanged.AddDynamic(this, &USurvivorHUDWidget::HandleTorchFlagChanged);
		Torch->OnBatteryChanged.AddDynamic(this, &USurvivorHUDWidget::HandleTorchBatteryChanged);
	}

	RefreshTorchStatus();
}

void USurvivorHUDWidget::HandleTorchFlagChanged(ATorchItem* Torch, bool bValue)
{
	RefreshTorchStatus();
}

void USurvivorHUDWidget::HandleTorchBatteryChanged(ATorchItem* Torch, float NormalizedCharge)
{
	RefreshTorchStatus();
}

void USurvivorHUDWidget::RefreshTorchStatus()
{
	const ATorchItem* Torch = WatchedTorch.Get();
	if (!Torch)
	{
		OnTorchStatusChanged(false, false, 0.0f, 0, false);
		return;
	}

	const UAmmoPouchComponent* Pouch = AmmoPouch.Get();
	const int32 Spare = Pouch ? Pouch->GetCount(Torch->GetBatteryType()) : 0;
	OnTorchStatusChanged(true, Torch->IsSwitchedOn(), Torch->GetChargeNormalized(), Spare, Torch->IsReloading());
}

void USurvivorHUDWidget::UpdateWeaponStatus()
{
	if (const AFirearmItem* Firearm = WatchedFirearm.Get())
	{
		const bool bReloading = Firearm->GetReloadState() != EFirearmReloadState::None;
		OnWeaponStatus(true, Firearm->GetCurrentSpread(), Firearm->GetAimAlpha(), bReloading, Firearm->GetReloadStepProgress());
	}
}

void USurvivorHUDWidget::HandleStaminaChanged(float NormalizedStamina)
{
	OnStaminaChanged(NormalizedStamina);
}

void USurvivorHUDWidget::HandleExhaustedChanged(bool bExhausted)
{
	OnExhaustedChanged(bExhausted);
}

void USurvivorHUDWidget::HandleFocusChanged(AActor* NewFocus, AActor* OldFocus)
{
	const UInteractionComponent* InteractionComp = Interaction.Get();
	OnInteractionPromptChanged(NewFocus != nullptr, InteractionComp ? InteractionComp->GetFocusedPrompt() : FText::GetEmpty());
}

void USurvivorHUDWidget::HandleHeldItemChanged(AHeldItem* NewItem, AHeldItem* OldItem)
{
	OnHeldItemChanged(NewItem, NewItem ? NewItem->GetDisplayName() : FText::GetEmpty());

	// Follow the flare in hand (if any) so the burn timer appears and disappears with it.
	if (AFlareItem* OldFlare = WatchedFlare.Get())
	{
		OldFlare->OnFlareStateChanged.RemoveDynamic(this, &USurvivorHUDWidget::HandleFlareStateChanged);
	}
	WatchedFlare = Cast<AFlareItem>(NewItem);
	if (AFlareItem* NewFlare = WatchedFlare.Get())
	{
		NewFlare->OnFlareStateChanged.AddDynamic(this, &USurvivorHUDWidget::HandleFlareStateChanged);
	}

	RefreshFlareTimer();
	WatchFirearm(NewItem);
	WatchTorch(NewItem);

	// The active slot changes with the held item, so refresh the slot highlight too.
	HandleInventoryChanged();
}

void USurvivorHUDWidget::HandleInventoryChanged()
{
	if (const UInventoryComponent* InventoryComp = Inventory.Get())
	{
		const UItemHolderComponent* HolderComp = ItemHolder.Get();
		OnInventoryChanged(InventoryComp->GetSlots(), HolderComp ? HolderComp->GetActiveSlot() : INDEX_NONE);
	}
}

void USurvivorHUDWidget::HandleFlareStateChanged(AFlareItem* Flare, EFlareState NewState)
{
	RefreshFlareTimer();
}

void USurvivorHUDWidget::RefreshFlareTimer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const AFlareItem* Flare = WatchedFlare.Get();
	if (Flare && Flare->IsBurning())
	{
		if (!World->GetTimerManager().IsTimerActive(FlareTimer))
		{
			World->GetTimerManager().SetTimer(FlareTimer, this, &USurvivorHUDWidget::UpdateFlareTimer, FlareTimerInterval, true);
		}
		UpdateFlareTimer();
	}
	else
	{
		World->GetTimerManager().ClearTimer(FlareTimer);
		OnFlareTimeChanged(false, 0.0f, 0.0f);
	}
}

void USurvivorHUDWidget::UpdateFlareTimer()
{
	if (const AFlareItem* Flare = WatchedFlare.Get())
	{
		OnFlareTimeChanged(true, Flare->GetBurnTimeRemaining(), Flare->GetBurnTimeRemainingNormalized());
	}
}
