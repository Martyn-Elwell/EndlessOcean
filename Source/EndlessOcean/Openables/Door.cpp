#include "Door.h"

#include "Components/StaticMeshComponent.h"

#define LOCTEXT_NAMESPACE "Door"

namespace Door
{
	/** Placeholder frame: jamb/lintel width and depth. */
	static constexpr float FrameWidth = 10.0f;
	static constexpr float FrameDepth = 15.0f;

	/** Gap between slab and frame so they don't z-fight or collide. */
	static constexpr float Gap = 0.5f;
}

ADoor::ADoor()
{
	FrameLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameLeft"));
	FrameLeft->SetupAttachment(Root);

	FrameRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrameRight"));
	FrameRight->SetupAttachment(Root);

	Motion.OpenRotation = FRotator(0.0f, 100.0f, 0.0f);
	Motion.OpenDuration = 1.0f;
	Motion.CloseDuration = 0.9f;

	OpenPrompt = LOCTEXT("OpenDoor", "Open door");
	ClosePrompt = LOCTEXT("CloseDoor", "Close door");
	LockedPrompt = LOCTEXT("DoorLocked", "Locked");
	UnlockPrompt = LOCTEXT("UnlockDoor", "Unlock door");
}

void ADoor::OnConstruction(const FTransform& Transform)
{
	if (bBuildPlaceholder)
	{
		const float Thickness = DoorSize.X;
		const float Width = DoorSize.Y;
		const float Height = DoorSize.Z;

		// The hinge sits on the left edge of the doorway; the slab extends from it along +Y.
		Hinge->SetRelativeLocation(FVector(0.0f, -Width * 0.5f, 0.0f));
		ShapePlaceholderBox(MovingMesh,
			FVector(0.0f, Width * 0.5f, Height * 0.5f + Door::Gap),
			FVector(Thickness, Width - 2.0f * Door::Gap, Height - Door::Gap),
			DoorColor);

		if (bPlaceholderFrame)
		{
			const float JambHeight = Height + Door::FrameWidth;
			ShapePlaceholderBox(FrameLeft,
				FVector(0.0f, -(Width + Door::FrameWidth) * 0.5f, JambHeight * 0.5f),
				FVector(Door::FrameDepth, Door::FrameWidth, JambHeight), FrameColor);
			ShapePlaceholderBox(FrameRight,
				FVector(0.0f, (Width + Door::FrameWidth) * 0.5f, JambHeight * 0.5f),
				FVector(Door::FrameDepth, Door::FrameWidth, JambHeight), FrameColor);
			ShapePlaceholderBox(FrameMesh,
				FVector(0.0f, 0.0f, Height + Door::FrameWidth * 0.5f),
				FVector(Door::FrameDepth, Width + 2.0f * Door::FrameWidth, Door::FrameWidth), FrameColor);
		}
		else
		{
			ClearPlaceholderPart(FrameLeft);
			ClearPlaceholderPart(FrameRight);
			ClearPlaceholderPart(FrameMesh);
		}
	}
	else
	{
		// Real art: FrameMesh and MovingMesh are left exactly as the Blueprint sets them.
		ClearPlaceholderPart(FrameLeft);
		ClearPlaceholderPart(FrameRight);
	}

	// Last, so the base class poses the (now sized) parts.
	Super::OnConstruction(Transform);
}

void ADoor::OnOpenStarting(AActor* OpenInstigator)
{
	if (!bOpenAwayFromInstigator || !OpenInstigator)
	{
		return;
	}

	/*
	 * Works for any mesh and any OpenRotation, rather than assuming which way a positive yaw swings:
	 * take the middle of the closed slab, see where the default open pose would move it, and if that's towards the
	 * instigator, open the other way. The door is closed here, so Mover is at its identity pose.
	 */
	const FTransform HingeTransform = Hinge->GetComponentTransform();
	const FVector ClosedCentre = MovingMesh->Bounds.Origin;
	const FVector LocalCentre = HingeTransform.InverseTransformPosition(ClosedCentre);
	const FVector OpenedCentre = HingeTransform.TransformPosition(GetMoverTransform(1.0f).TransformPosition(LocalCentre));

	const FVector SwingDirection = OpenedCentre - ClosedCentre;
	const FVector ToInstigator = OpenInstigator->GetActorLocation() - ClosedCentre;
	if (FVector::DotProduct(SwingDirection, ToInstigator) > 0.0f)
	{
		MotionSign = -1.0f;
	}
}

#undef LOCTEXT_NAMESPACE
