#include "FearAudioComponent.h"

#include "Components/AudioComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace FearAudio
{
	/** Seconds over which panting volume follows fear changes (smooths the 10 Hz fear updates). */
	static constexpr float VolumeAdjustTime = 0.25f;
}

UFearAudioComponent::UFearAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UFearAudioComponent::BeginPlay()
{
	Super::BeginPlay();

	Fear = GetOwner()->FindComponentByClass<UFearComponent>();
	if (UFearComponent* FearComp = Fear.Get())
	{
		FearComp->OnFearChanged.AddDynamic(this, &UFearAudioComponent::HandleFearChanged);
		HandleFearChanged(FearComp->GetFearNormalized());
	}
}

void UFearAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UFearComponent* FearComp = Fear.Get())
	{
		FearComp->OnFearChanged.RemoveDynamic(this, &UFearAudioComponent::HandleFearChanged);
	}
	if (PantingAudio)
	{
		PantingAudio->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

void UFearAudioComponent::RegisterFearAudio(UAudioComponent* AudioComponent)
{
	if (!AudioComponent)
	{
		return;
	}

	FearAudioComponents.AddUnique(AudioComponent);
	if (const UFearComponent* FearComp = Fear.Get())
	{
		AudioComponent->SetFloatParameter(FearParameterName, FearComp->GetFearNormalized());
	}
}

void UFearAudioComponent::UnregisterFearAudio(UAudioComponent* AudioComponent)
{
	FearAudioComponents.RemoveSwap(AudioComponent);
}

void UFearAudioComponent::HandleFearChanged(float NormalizedFear)
{
	UpdatePanting(NormalizedFear);

	/*
	 * SetFloatParameter sends a named value to whatever is playing: a MetaSound input with that name, or a Sound Cue
	 * "Continuous Modulator"/parameter node. Sounds without a matching input just ignore it, so it's always safe.
	 */
	if (PantingAudio)
	{
		PantingAudio->SetFloatParameter(FearParameterName, NormalizedFear);
	}

	// Iterate backwards so stale (destroyed) entries can be removed in place.
	for (int32 Index = FearAudioComponents.Num() - 1; Index >= 0; --Index)
	{
		if (UAudioComponent* AudioComponent = FearAudioComponents[Index].Get())
		{
			AudioComponent->SetFloatParameter(FearParameterName, NormalizedFear);
		}
		else
		{
			FearAudioComponents.RemoveAtSwap(Index);
		}
	}
}

void UFearAudioComponent::UpdatePanting(float NormalizedFear)
{
	if (!PantingSound)
	{
		return; // no asset yet
	}

	if (NormalizedFear < PantingStartFear)
	{
		if (bPantingAudible && PantingAudio)
		{
			PantingAudio->FadeOut(PantingFadeTime, 0.0f);
		}
		bPantingAudible = false;
		return;
	}

	// 0 at PantingStartFear, 1 at full fear.
	const float Alpha = FMath::GetRangePct(PantingStartFear, 1.0f, NormalizedFear);
	const float Shaped = PantingVolumeCurve
		? FMath::Clamp(PantingVolumeCurve->GetFloatValue(Alpha), 0.0f, 1.0f)
		: Alpha * Alpha; // ease-in: stays quiet for a while, then climbs
	const float Volume = FMath::Lerp(PantingMinVolume, PantingMaxVolume, Shaped);

	if (!PantingAudio)
	{
		// Attached to the owner so it follows the player. bAutoDestroy is false because we keep and reuse it.
		PantingAudio = UGameplayStatics::SpawnSoundAttached(PantingSound, GetOwner()->GetRootComponent(),
			NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed*/ true,
			/*VolumeMultiplier*/ 1.0f, /*PitchMultiplier*/ 1.0f, /*StartTime*/ 0.0f, /*AttenuationSettings*/ nullptr,
			/*ConcurrencySettings*/ nullptr, /*bAutoDestroy*/ false);
		if (!PantingAudio)
		{
			return;
		}
		PantingAudio->Stop(); // spawned playing; FadeIn below restarts it from silence
	}

	PantingAudio->SetPitchMultiplier(FMath::Lerp(1.0f, PantingMaxPitch, Alpha));

	if (!bPantingAudible)
	{
		PantingAudio->FadeIn(PantingFadeTime, Volume);
		bPantingAudible = true;
	}
	else
	{
		PantingAudio->AdjustVolume(FearAudio::VolumeAdjustTime, Volume);
	}
}

bool UFearAudioComponent::PlayVoiceLine(FGameplayTag Line, bool bInterrupt)
{
	const FFearVoiceLineSet* Set = VoiceLines.Find(Line);
	if (!Set)
	{
		return false;
	}

	const UFearComponent* FearComp = Fear.Get();
	const bool bDesperate = FearComp && FearComp->GetFearLevel() >= DesperateLevel && !Set->Desperate.IsEmpty();
	const TArray<TObjectPtr<USoundBase>>& Takes = bDesperate ? Set->Desperate : Set->Calm;
	if (Takes.IsEmpty())
	{
		return false;
	}

	if (UAudioComponent* Playing = CurrentVoice.Get(); Playing && Playing->IsPlaying())
	{
		if (!bInterrupt)
		{
			return false;
		}
		Playing->Stop();
	}

	// Pick a random take, avoiding the one played last time (when there's a choice).
	const USoundBase* Last = LastVoiceTakes.FindRef(Line);
	int32 Index = FMath::RandHelper(Takes.Num());
	if (Takes.Num() > 1 && Takes[Index] == Last)
	{
		Index = (Index + 1 + FMath::RandHelper(Takes.Num() - 1)) % Takes.Num();
	}

	USoundBase* Take = Takes[Index];
	if (!Take)
	{
		return false;
	}

	UAudioComponent* Voice = UGameplayStatics::SpawnSoundAttached(Take, GetOwner()->GetRootComponent());
	if (Voice && FearComp)
	{
		Voice->SetFloatParameter(FearParameterName, FearComp->GetFearNormalized());
	}

	CurrentVoice = Voice;
	LastVoiceTakes.Add(Line, Take);
	return Voice != nullptr;
}
