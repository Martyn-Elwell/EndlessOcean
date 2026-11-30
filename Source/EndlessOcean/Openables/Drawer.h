#pragma once

#include "CoreMinimal.h"
#include "OpenableActor.h"
#include "Drawer.generated.h"

class UBoxComponent;

/**
 * A drawer to search. By default it slides 35 cm out along the actor's +X (towards whoever stands in front of it).
 *
 * Contents: put items, battery pickups or keys inside the drawer box in the level. When play starts, every physics
 * actor resting in ContentsBox is attached to the drawer with physics off, so it slides out with it. Picking an item
 * up takes it out as normal. A closed drawer's front hides its contents from interaction, so they can only be taken
 * once it's open.
 *
 * The actor's origin is the centre of the (closed) drawer box. With bBuildPlaceholder on, the drawer (an open-top
 * box) and an optional carcass around it are cubes sized from DrawerSize, so every placed drawer can differ.
 * A chest of drawers is several drawers stacked, each its own actor (interaction focuses whole actors).
 *
 * For real art: make a Blueprint, untick bBuildPlaceholder, set MovingMesh (the drawer) and FrameMesh (the carcass),
 * and size ContentsBox to the inside of the drawer.
 */
UCLASS(Blueprintable, PrioritizeCategories=(Drawer, Openable, Lock, Sound, Noise))
class ENDLESSOCEAN_API ADrawer : public AOpenableActor
{
	GENERATED_BODY()

public:

	ADrawer();

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Attaches physics actors found inside ContentsBox to the drawer (see the class comment). */
	void GatherContents();

	/** The inside of the drawer. Anything resting in it at the start of play rides along with the drawer. Doesn't collide. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UBoxComponent> ContentsBox;

	/** Placeholder drawer sides, bottom and back (MovingMesh is the front). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> DrawerParts;

	/** Placeholder carcass sides, top and bottom (FrameMesh is the back). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> CarcassParts;

	/** Attach the contents at the start of play. Untick if you want loose items that don't move with the drawer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer")
	bool bCarryContents = true;

	/** Build the drawer (and carcass) from cube primitives. Untick when real meshes are assigned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer")
	bool bBuildPlaceholder = true;

	/** Placeholder drawer outer size: depth (X), width (Y), height (Z). ContentsBox follows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer", meta=(EditCondition="bBuildPlaceholder", EditConditionHides, Units="cm"))
	FVector DrawerSize = FVector(45.0f, 50.0f, 18.0f);

	/** Placeholder panel thickness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer", meta=(EditCondition="bBuildPlaceholder", EditConditionHides, ClampMin=0.2, ClampMax=10, Units="cm"))
	float PanelThickness = 1.5f;

	/** Also build a placeholder carcass (the cabinet the drawer slides in). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer", meta=(EditCondition="bBuildPlaceholder", EditConditionHides))
	bool bPlaceholderCarcass = true;

	/** Placeholder drawer colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer", meta=(EditCondition="bBuildPlaceholder", EditConditionHides))
	FLinearColor DrawerColor = FLinearColor(0.35f, 0.22f, 0.12f);

	/** Placeholder carcass colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drawer", meta=(EditCondition="bBuildPlaceholder && bPlaceholderCarcass", EditConditionHides))
	FLinearColor CarcassColor = FLinearColor(0.22f, 0.14f, 0.08f);
};
