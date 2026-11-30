#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FearComponent.h" // full include: EFearLevel is a UPROPERTY value type here
#include "GameplayTagContainer.h"
#include "FearAudioComponent.generated.h"

class UAudioComponent;
class UCurveFloat;
class USoundBase;

/** The calm and desperate takes of one kind of voice line (e.g. Voice.Pain). */
USTRUCT(BlueprintType)
struct FFearVoiceLineSet
{
	GENERATED_BODY()

	/** Takes used below DesperateLevel. One is picked at random, never the same one twice in a row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice")
	TArray<TObjectPtr<USoundBase>> Calm;

	/** Takes used at DesperateLevel and above. If empty, the calm takes are used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Voice")
	TArray<TObjectPtr<USoundBase>> Desperate;
};

/**
 * Makes the player sound as scared as UFearComponent says they are.
 *
 * SOUND ASSETS DON'T EXIST YET. Everything here is ready to use: assign the sounds on BP_SurvivorCharacter's
 * FearAudio component once they do. With nothing assigned it does nothing (and costs almost nothing).
 *
 *  - Panting: a looping sound whose volume and pitch follow fear. Silent while calm, clearly audible when terrified.
 *  - A "Fear" audio parameter (0 to 1) pushed to the panting loop and to any audio component registered with
 *    RegisterFearAudio. A MetaSound (or a Sound Cue with a parameter-driven crossfade) can use it to blend from a
 *    calm to a desperate variant of any sound: footsteps, breathing, heartbeat, music stems.
 *  - Voice lines: PlayVoiceLine(Voice.Pain) plays a calm or desperate take depending on the fear level.
 *    The existing Content/Sounds/Player_Voice/Experssions clips (Effort, Pain) are candidates.
 *
 * Unity comparison: like an AudioSource whose volume a script drives, plus an Animator-style parameter on the
 * mixer. Unreal's "audio parameters" (SetFloatParameter) are the MetaSound equivalent of exposed mixer parameters.
 */
UCLASS(ClassGroup=(EndlessOcean), PrioritizeCategories=(Panting, FearParameter, Voice), meta=(BlueprintSpawnableComponent))
class ENDLESSOCEAN_API UFearAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UFearAudioComponent();

	/**
	 * Plays a voice line for the given tag (e.g. Voice.Pain), choosing the calm or desperate takes by fear level.
	 * Returns false if there's nothing to play, or another line is still playing and bInterrupt is false.
	 *
	 * Not called by anything yet: hook it up as voice assets and the events that use them (damage, the monster,
	 * climbing out of water) are added.
	 */
	UFUNCTION(BlueprintCallable, Category="FearAudio")
	bool PlayVoiceLine(UPARAM(meta=(Categories="Voice")) FGameplayTag Line, bool bInterrupt = false);

	/**
	 * Registers an audio component to receive the "Fear" parameter whenever fear changes (and once immediately).
	 * Use it for any sound whose MetaSound has a Fear input, e.g. a heartbeat or music layer. Weakly held, so
	 * destroyed components simply drop out.
	 */
	UFUNCTION(BlueprintCallable, Category="FearAudio")
	void RegisterFearAudio(UAudioComponent* AudioComponent);

	/** Stops sending the Fear parameter to an audio component. */
	UFUNCTION(BlueprintCallable, Category="FearAudio")
	void UnregisterFearAudio(UAudioComponent* AudioComponent);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Panting ---

	/** Looping panting sound. Not assigned yet: there's no panting asset. Must be set to loop. */
	UPROPERTY(EditAnywhere, Category="Panting")
	TObjectPtr<USoundBase> PantingSound;

	/** Fear at which panting starts to be heard. Below this it fades out completely. */
	UPROPERTY(EditAnywhere, Category="Panting", meta=(ClampMin=0, ClampMax=1))
	float PantingStartFear = 0.2f;

	/** Volume just above PantingStartFear. */
	UPROPERTY(EditAnywhere, Category="Panting", meta=(ClampMin=0, ClampMax=2))
	float PantingMinVolume = 0.05f;

	/** Volume at full fear. */
	UPROPERTY(EditAnywhere, Category="Panting", meta=(ClampMin=0, ClampMax=2))
	float PantingMaxVolume = 1.0f;

	/**
	 * Optional shape for the volume, from PantingStartFear (curve time 0) to full fear (time 1), returning 0 to 1
	 * between PantingMinVolume and PantingMaxVolume. Empty = a gentle ease-in (quiet for longer, then rising).
	 */
	UPROPERTY(EditAnywhere, Category="Panting")
	TObjectPtr<UCurveFloat> PantingVolumeCurve;

	/** Pitch at full fear (1 = unchanged). A little higher sounds more frantic. */
	UPROPERTY(EditAnywhere, Category="Panting", meta=(ClampMin=0.5, ClampMax=2))
	float PantingMaxPitch = 1.12f;

	/** Seconds to fade panting in or out when it starts or stops. */
	UPROPERTY(EditAnywhere, Category="Panting", meta=(ClampMin=0, ClampMax=5, Units="s"))
	float PantingFadeTime = 1.0f;

	// --- Fear parameter ---

	/** Name of the float parameter set on the panting loop and on registered audio components. */
	UPROPERTY(EditAnywhere, Category="FearParameter")
	FName FearParameterName = TEXT("Fear");

	// --- Voice ---

	/** Voice lines by kind. Not filled yet: assign takes once the voice assets are chosen. */
	UPROPERTY(EditAnywhere, Category="Voice", meta=(Categories="Voice"))
	TMap<FGameplayTag, FFearVoiceLineSet> VoiceLines;

	/** From this fear level up, desperate takes are used. */
	UPROPERTY(EditAnywhere, Category="Voice")
	EFearLevel DesperateLevel = EFearLevel::Afraid;

private:

	/** The fear source on the same actor. */
	TWeakObjectPtr<UFearComponent> Fear;

	/** The running panting loop (created when first needed). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> PantingAudio;

	/** The voice line currently playing, to avoid talking over ourselves. */
	TWeakObjectPtr<UAudioComponent> CurrentVoice;

	/** Last take played per line, to avoid immediate repeats. */
	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<USoundBase>> LastVoiceTakes;

	/** Components receiving the Fear parameter. */
	TArray<TWeakObjectPtr<UAudioComponent>> FearAudioComponents;

	/** Whether the panting loop is meant to be audible (so fades start only on changes). */
	bool bPantingAudible = false;

	UFUNCTION()
	void HandleFearChanged(float NormalizedFear);

	/** Volume and pitch of the panting loop at this fear. */
	void UpdatePanting(float NormalizedFear);
};
