#include "FearComponent.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "LightingSubsystem.h"
#include "TimerManager.h"

namespace FearComponent
{
	/** "eo.Fear.Debug 1" prints fear, its level, monster threat and the darkness timer on screen. */
	static TAutoConsoleVariable<bool> CVarDebug(
		TEXT("eo.Fear.Debug"),
		false,
		TEXT("Show the local player's fear readout on screen."),
		ECVF_Cheat);

	/**
	 * "eo.Fear <0-1>" sets the local player's fear instantly, to test sway and audio at a given level. Fear then
	 * carries on following its normal rules (it'll recover in light), so use eo.Fear again to hold a level.
	 */
	static FAutoConsoleCommandWithWorldAndArgs SetFearCommand(
		TEXT("eo.Fear"),
		TEXT("Set the local player's fear. Usage: eo.Fear <0-1>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
			UFearComponent* FearComp = Pawn ? Pawn->FindComponentByClass<UFearComponent>() : nullptr;
			if (FearComp && Args.Num() > 0)
			{
				FearComp->SetFear(FCString::Atof(*Args[0]), true);
			}
		}));

	/** Smoothed changes smaller than this aren't broadcast (they'd be invisible and inaudible anyway). */
	static constexpr float BroadcastThreshold = 0.002f;

	/** Key for the on-screen debug message, so each update replaces the last instead of stacking up. */
	static constexpr int32 DebugMessageKey = 0x4FEA2;
}

UFearComponent::UFearComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UFearComponent::BeginPlay()
{
	Super::BeginPlay();

	GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &UFearComponent::UpdateFear, UpdateInterval, true);
	BroadcastIfChanged();
}

void UFearComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(UpdateTimer);
	Super::EndPlay(EndPlayReason);
}

void UFearComponent::AddFear(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	Fear = FMath::Min(Fear + Amount, 1.0f);
	TimeSinceFearIncrease = 0.0f;
}

void UFearComponent::ReduceFear(float Amount)
{
	Fear = FMath::Max(Fear - FMath::Max(Amount, 0.0f), 0.0f);
}

void UFearComponent::SetFear(float NewFear, bool bInstant)
{
	Fear = FMath::Clamp(NewFear, 0.0f, 1.0f);
	TimeSinceFearIncrease = 0.0f;

	if (bInstant)
	{
		SmoothedFear = Fear;
		UpdateFearLevel();
		BroadcastIfChanged();
	}
}

void UFearComponent::NotifyMonsterSighted(AActor* Monster)
{
	const double Now = GetWorld()->GetTimeSeconds();

	if (const double* LastTime = LastSightingTimes.Find(Monster))
	{
		if (Now - *LastTime < MonsterSightedCooldown)
		{
			return;
		}
	}

	// Drop entries for monsters that no longer exist before adding, so the map can't grow forever.
	for (auto It = LastSightingTimes.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	LastSightingTimes.Add(Monster, Now);
	AddFear(MonsterSightedFear);
}

void UFearComponent::SetMonsterThreat(float NormalizedThreat)
{
	MonsterThreat = FMath::Clamp(NormalizedThreat, 0.0f, 1.0f);
}

void UFearComponent::UpdateFear()
{
	const float DeltaTime = UpdateInterval;
	TimeSinceFearIncrease += DeltaTime;

	// --- Darkness ---
	// No lighting subsystem (shouldn't happen in a game world) means we can't tell, so assume lit rather than scare.
	const ULightingSubsystem* Lighting = UWorld::GetSubsystem<ULightingSubsystem>(GetWorld());
	bInDarkness = Lighting && !Lighting->IsActorLit(GetOwner());
	TimeInDarkness = bInDarkness ? TimeInDarkness + DeltaTime : 0.0f;

	if (bDarknessRaisesFear && bInDarkness && TimeInDarkness >= DarknessGracePeriod && Fear < DarknessFearCap)
	{
		Fear = FMath::Min(Fear + DarknessFearRate * DeltaTime, DarknessFearCap);
		TimeSinceFearIncrease = 0.0f;
	}

	// --- Monster ---
	if (MonsterThreat > 0.0f)
	{
		Fear = FMath::Min(Fear + MonsterThreatFearRate * MonsterThreat * DeltaTime, 1.0f);
		Fear = FMath::Max(Fear, MonsterThreat * MonsterThreatFloor);
		TimeSinceFearIncrease = 0.0f;
	}

	// --- Recovery ---
	if (TimeSinceFearIncrease >= RecoveryDelay && Fear > 0.0f)
	{
		if (!bInDarkness)
		{
			Fear = FMath::Max(Fear - RecoveryRate * DeltaTime, 0.0f);
		}
		else if (Fear > DarknessFearCap)
		{
			// In the dark, left-over monster fear drains slowly, but only down to what darkness alone would cause.
			Fear = FMath::Max(Fear - RecoveryRate * DarkRecoveryScale * DeltaTime, DarknessFearCap);
		}
	}

	// --- Smoothing ---
	SmoothedFear = FMath::FInterpTo(SmoothedFear, Fear, DeltaTime, SmoothingSpeed);
	if (FMath::IsNearlyEqual(SmoothedFear, Fear, 0.001f))
	{
		SmoothedFear = Fear;
	}

	UpdateFearLevel();
	BroadcastIfChanged();
	DrawDebug();
}

void UFearComponent::UpdateFearLevel()
{
	EFearLevel NewLevel = EFearLevel::Calm;
	if (SmoothedFear >= TerrifiedThreshold)
	{
		NewLevel = EFearLevel::Terrified;
	}
	else if (SmoothedFear >= AfraidThreshold)
	{
		NewLevel = EFearLevel::Afraid;
	}
	else if (SmoothedFear >= UneasyThreshold)
	{
		NewLevel = EFearLevel::Uneasy;
	}

	if (NewLevel != FearLevel)
	{
		const EFearLevel OldLevel = FearLevel;
		FearLevel = NewLevel;
		OnFearLevelChanged.Broadcast(NewLevel, OldLevel);
	}
}

void UFearComponent::BroadcastIfChanged()
{
	// Always broadcast exact 0 and 1, so listeners settle precisely at the ends.
	const bool bAtEnd = (SmoothedFear == 0.0f || SmoothedFear == 1.0f) && SmoothedFear != LastBroadcastFear;
	if (bAtEnd || FMath::Abs(SmoothedFear - LastBroadcastFear) >= FearComponent::BroadcastThreshold)
	{
		LastBroadcastFear = SmoothedFear;
		OnFearChanged.Broadcast(SmoothedFear);
	}
}

void UFearComponent::DrawDebug() const
{
#if !UE_BUILD_SHIPPING
	if (GEngine && FearComponent::CVarDebug.GetValueOnGameThread())
	{
		const FString Text = FString::Printf(TEXT("Fear %.2f (raw %.2f) %s | %s %.1fs | Monster threat %.2f"),
			SmoothedFear, Fear,
			*StaticEnum<EFearLevel>()->GetNameStringByValue(static_cast<int64>(FearLevel)),
			bInDarkness ? TEXT("DARK") : TEXT("lit"), TimeInDarkness,
			MonsterThreat);

		// Lasts slightly longer than one update, so it stays up continuously while the cvar is on.
		GEngine->AddOnScreenDebugMessage(FearComponent::DebugMessageKey, UpdateInterval * 1.5f,
			bInDarkness ? FColor::Orange : FColor::Cyan, Text);
	}
#endif
}
