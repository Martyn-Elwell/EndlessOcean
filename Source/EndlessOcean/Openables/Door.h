#pragma once

#include "CoreMinimal.h"
#include "OpenableActor.h"
#include "Door.generated.h"

class UMaterialInstanceDynamic;

/**
 * A hinged door. By default it swings 100 degrees, away from whoever opens it, so it never swings into the player.
 *
 * The actor's origin is the middle of the doorway at floor level; the door closes across the actor's Y axis
 * (X points through the doorway). With bBuildPlaceholder on, the slab and frame are cubes sized from DoorSize,
 * so every placed door can be a different size. For real art: make a Blueprint, untick bBuildPlaceholder, set the
 * meshes on MovingMesh and FrameMesh, and move Hinge to the hinge edge of the mesh.
 *
 * FOR THE MONSTER (not built yet): a closed door blocks the nav mesh. When the monster arrives it will need a
 * NavLinkProxy or a nav modifier per door so it can path through, and it can call Open() itself.
 */
UCLASS(Blueprintable, PrioritizeCategories=(Door, Openable, Lock, Sound, Noise))
class ENDLESSOCEAN_API ADoor : public AOpenableActor
{
	GENERATED_BODY()

public:

	ADoor();

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void OnOpenStarting(AActor* OpenInstigator) override;

	/** Pick the swing direction each time it opens so the door moves away from the instigator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door")
	bool bOpenAwayFromInstigator = true;

	/** Build the slab (and frame) from cube primitives. Untick when real meshes are assigned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door")
	bool bBuildPlaceholder = true;

	/** Placeholder slab size: thickness (X), width (Y), height (Z). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta=(EditCondition="bBuildPlaceholder", EditConditionHides, Units="cm"))
	FVector DoorSize = FVector(5.0f, 100.0f, 210.0f);

	/** Also build a placeholder frame (two jambs and a lintel) around the slab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta=(EditCondition="bBuildPlaceholder", EditConditionHides))
	bool bPlaceholderFrame = true;

	/** Placeholder slab colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta=(EditCondition="bBuildPlaceholder", EditConditionHides))
	FLinearColor DoorColor = FLinearColor(0.18f, 0.24f, 0.22f);

	/** Placeholder frame colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta=(EditCondition="bBuildPlaceholder && bPlaceholderFrame", EditConditionHides))
	FLinearColor FrameColor = FLinearColor(0.1f, 0.1f, 0.1f);

	/** Placeholder left jamb. FrameMesh is the lintel. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> FrameLeft;

	/** Placeholder right jamb. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> FrameRight;
};
