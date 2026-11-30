#include "OpenableActor.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KeyringComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Perception/AISense_Hearing.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "OpenableActor"

AOpenableActor::AOpenableActor()
{
	// Tick only runs while moving: it's switched on in StartMotion and off in FinishMotion.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameMesh"));
	FrameMesh->SetupAttachment(Root);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);

	Mover = CreateDefaultSubobject<USceneComponent>(TEXT("Mover"));
	Mover->SetupAttachment(Hinge);

	MovingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MovingMesh"));
	MovingMesh->SetupAttachment(Mover);

	MovingAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("MovingAudio"));
	MovingAudio->SetupAttachment(Mover);
	MovingAudio->bAutoActivate = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	PlaceholderCube = CubeMesh.Object;
	PlaceholderMaterial = ShapeMaterial.Object;

	OpenPrompt = LOCTEXT("Open", "Open");
	ClosePrompt = LOCTEXT("Close", "Close");
	LockedPrompt = LOCTEXT("Locked", "Locked");
	UnlockPrompt = LOCTEXT("Unlock", "Unlock");
}

void AOpenableActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Runs in the editor on every change, so the level always shows the closed pose (or the open one while previewing,
	// or when set to start open).
	Progress = (bStartOpen || bPreviewingOpen) ? 1.0f : 0.0f;
	ApplyPose();
}

void AOpenableActor::BeginPlay()
{
	Super::BeginPlay();

	bPreviewingOpen = false;
	Progress = bStartOpen ? 1.0f : 0.0f;
	OpenState = bStartOpen ? EOpenState::Open : EOpenState::Closed;
	ApplyPose();

	if (MovingLoopSound)
	{
		MovingAudio->SetSound(MovingLoopSound);
	}
}

void AOpenableActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(AutoCloseTimer);
	Super::EndPlay(EndPlayReason);
}

bool AOpenableActor::Open(AActor* OpenInstigator)
{
	if (bLocked || IsOpenOrOpening())
	{
		return false;
	}

	StartMotion(true, OpenInstigator);
	return true;
}

bool AOpenableActor::Close(AActor* CloseInstigator)
{
	if (!IsOpenOrOpening())
	{
		return false;
	}

	StartMotion(false, CloseInstigator);
	return true;
}

bool AOpenableActor::Toggle(AActor* ToggleInstigator)
{
	return IsOpenOrOpening() ? Close(ToggleInstigator) : Open(ToggleInstigator);
}

void AOpenableActor::Lock()
{
	if (!bLocked)
	{
		bLocked = true;
		OnLockChanged.Broadcast(this, true);
	}
}

void AOpenableActor::Unlock()
{
	if (bLocked)
	{
		bLocked = false;
		OnLockChanged.Broadcast(this, false);
	}
}

void AOpenableActor::Interact_Implementation(AActor* InteractInstigator)
{
	if (bLocked)
	{
		UKeyringComponent* Keyring = InteractInstigator ? InteractInstigator->FindComponentByClass<UKeyringComponent>() : nullptr;

		// An empty RequiredKey means "no key opens this" (only a script can Unlock it), not "any key".
		if (RequiredKey.IsValid() && Keyring && Keyring->HasKey(RequiredKey))
		{
			if (bConsumeKey)
			{
				Keyring->RemoveKey(RequiredKey);
			}
			PlaySound(UnlockSound);
			Unlock();
			Open(InteractInstigator);
		}
		else
		{
			PlaySound(LockedSound);
			ReportNoise(InteractInstigator);
			OnLockedAttempt.Broadcast(this, InteractInstigator);
		}
		return;
	}

	Toggle(InteractInstigator);
}

FText AOpenableActor::GetInteractionPrompt_Implementation() const
{
	if (bLocked)
	{
		// The interface doesn't pass the looker, and this is single-player, so ask the local player's keyring.
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		const UKeyringComponent* Keyring = Player ? Player->FindComponentByClass<UKeyringComponent>() : nullptr;
		const bool bHasKey = RequiredKey.IsValid() && Keyring && Keyring->HasKey(RequiredKey);
		return bHasKey ? UnlockPrompt : LockedPrompt;
	}

	return IsOpenOrOpening() ? ClosePrompt : OpenPrompt;
}

void AOpenableActor::StartMotion(bool bOpening, AActor* MotionInstigator)
{
	GetWorld()->GetTimerManager().ClearTimer(AutoCloseTimer);

	// Only choose a new direction from fully closed. Reversing mid-swing must keep the current direction, or the
	// door would jump to the mirrored pose.
	if (bOpening && OpenState == EOpenState::Closed)
	{
		MotionSign = 1.0f;
		OnOpenStarting(MotionInstigator);
	}

	if (bOpening)
	{
		PlaySound(OpenSound);
	}
	if (MovingAudio->GetSound() && !MovingAudio->IsPlaying())
	{
		MovingAudio->Play();
	}

	ReportNoise(MotionInstigator);
	SetOpenState(bOpening ? EOpenState::Opening : EOpenState::Closing);
	SetActorTickEnabled(true);
}

void AOpenableActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bOpening = OpenState == EOpenState::Opening;
	const float Duration = FMath::Max(bOpening ? Motion.OpenDuration : Motion.CloseDuration, KINDA_SMALL_NUMBER);

	// Progress moves linearly in time; easing is applied when posing. Reversing mid-way therefore continues smoothly
	// from the current point and takes only the remaining fraction of the duration.
	Progress = FMath::Clamp(Progress + (bOpening ? 1.0f : -1.0f) * DeltaSeconds / Duration, 0.0f, 1.0f);
	ApplyPose();

	if ((bOpening && Progress >= 1.0f) || (!bOpening && Progress <= 0.0f))
	{
		FinishMotion();
	}
}

void AOpenableActor::FinishMotion()
{
	SetActorTickEnabled(false);
	MovingAudio->Stop();

	if (OpenState == EOpenState::Opening)
	{
		SetOpenState(EOpenState::Open);
		if (AutoCloseDelay > 0.0f)
		{
			// A weak lambda does nothing if this actor has been destroyed by the time the timer fires.
			GetWorld()->GetTimerManager().SetTimer(AutoCloseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Close(nullptr);
			}), AutoCloseDelay, false);
		}
	}
	else
	{
		PlaySound(ClosedSound);
		SetOpenState(EOpenState::Closed);
	}
}

void AOpenableActor::ApplyPose()
{
	// Default easing: smoothstep (slow start, slow finish), like a hand pushing and stopping a door.
	const float Eased = Motion.EaseCurve
		? Motion.EaseCurve->GetFloatValue(Progress)
		: FMath::SmoothStep(0.0f, 1.0f, Progress);

	Mover->SetRelativeTransform(GetMoverTransform(Eased));
}

FTransform AOpenableActor::GetMoverTransform(float EasedAlpha) const
{
	// Scaling a rotator scales each axis; for the small, single-axis rotations of doors and lids that's exactly a
	// proportion of the swing. Quaternion slerp would only matter for big multi-axis rotations.
	const FRotator Rotation = Motion.OpenRotation * (EasedAlpha * MotionSign);
	const FVector Location = Motion.OpenLocationOffset * (EasedAlpha * MotionSign);
	return FTransform(Rotation, Location);
}

void AOpenableActor::ShapePlaceholderBox(UStaticMeshComponent* Part, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color) const
{
	if (!Part)
	{
		return;
	}
	if (SizeCm.GetMin() <= 0.0f)
	{
		ClearPlaceholderPart(Part);
		return;
	}

	Part->SetStaticMesh(PlaceholderCube);
	Part->SetVisibility(true);
	Part->SetRelativeLocation(Centre);
	Part->SetRelativeRotation(FRotator::ZeroRotator);
	Part->SetRelativeScale3D(SizeCm / 100.0f); // the engine cube is 100 cm on each side, centred on its origin

	// Reuse the part's dynamic material if it already has one, so repeated OnConstruction calls don't pile up new ones.
	UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
	if (!Material)
	{
		Part->SetMaterial(0, PlaceholderMaterial);
		Material = Part->CreateDynamicMaterialInstance(0);
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AOpenableActor::ClearPlaceholderPart(UStaticMeshComponent* Part)
{
	if (Part)
	{
		Part->SetStaticMesh(nullptr);
		Part->SetVisibility(false);
	}
}

void AOpenableActor::PreviewOpen()
{
	bPreviewingOpen = true;
	MotionSign = 1.0f;
	Progress = 1.0f;
	ApplyPose();
}

void AOpenableActor::PreviewClosed()
{
	bPreviewingOpen = false;
	Progress = 0.0f;
	ApplyPose();
}

void AOpenableActor::SetOpenState(EOpenState NewState)
{
	if (OpenState != NewState)
	{
		OpenState = NewState;
		OnOpenStateChanged.Broadcast(this, NewState);
	}
}

void AOpenableActor::ReportNoise(AActor* NoiseInstigator)
{
	if (NoiseLoudness > 0.0f)
	{
		// The hearing sense is part of AI Perception. With no perceiving AI in the level this is a cheap no-op.
		UAISense_Hearing::ReportNoiseEvent(GetWorld(), Mover->GetComponentLocation(), NoiseLoudness,
			NoiseInstigator ? NoiseInstigator : this, NoiseRange);
	}
}

void AOpenableActor::PlaySound(USoundBase* Sound) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Mover->GetComponentLocation());
	}
}

#undef LOCTEXT_NAMESPACE
