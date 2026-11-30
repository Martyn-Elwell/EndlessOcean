#include "Drawer.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "Drawer"

namespace Drawer
{
	/** Gap between drawer and carcass. */
	static constexpr float Clearance = 0.5f;

	/** Indices into DrawerParts and CarcassParts. */
	enum EDrawerPart : int32 { DrawerBottom, DrawerLeft, DrawerRight, DrawerBack, DrawerPartCount };
	enum ECarcassPart : int32 { CarcassTop, CarcassBottom, CarcassLeft, CarcassRight, CarcassPartCount };
}

ADrawer::ADrawer()
{
	/*
	 * Components made in a loop still need unique names: CreateDefaultSubobject names are how Unreal matches a
	 * component in a Blueprint or a saved level back to the one the constructor made. Renaming them later breaks
	 * saved overrides, so these names are permanent.
	 */
	static const TCHAR* DrawerNames[] = { TEXT("DrawerBottom"), TEXT("DrawerLeft"), TEXT("DrawerRight"), TEXT("DrawerBack") };
	static const TCHAR* CarcassNames[] = { TEXT("CarcassTop"), TEXT("CarcassBottom"), TEXT("CarcassLeft"), TEXT("CarcassRight") };
	static_assert(UE_ARRAY_COUNT(DrawerNames) == Drawer::DrawerPartCount && UE_ARRAY_COUNT(CarcassNames) == Drawer::CarcassPartCount);

	for (const TCHAR* Name : DrawerNames)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Mover);
		DrawerParts.Add(Part);
	}
	for (const TCHAR* Name : CarcassNames)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		CarcassParts.Add(Part);
	}

	// A query volume only: we search it once with an overlap test, so it must never block anything (least of all
	// the interaction trace aimed at the items inside).
	ContentsBox = CreateDefaultSubobject<UBoxComponent>(TEXT("ContentsBox"));
	ContentsBox->SetupAttachment(Mover);
	ContentsBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ContentsBox->SetLineThickness(0.5f);

	Motion.OpenLocationOffset = FVector(35.0f, 0.0f, 0.0f);
	Motion.OpenDuration = 0.45f;
	Motion.CloseDuration = 0.35f;
	NoiseLoudness = 0.5f;

	OpenPrompt = LOCTEXT("OpenDrawer", "Open drawer");
	ClosePrompt = LOCTEXT("CloseDrawer", "Close drawer");
	LockedPrompt = LOCTEXT("DrawerLocked", "Locked");
	UnlockPrompt = LOCTEXT("UnlockDrawer", "Unlock drawer");
}

void ADrawer::OnConstruction(const FTransform& Transform)
{
	using namespace Drawer;

	if (bBuildPlaceholder)
	{
		const float D = DrawerSize.X;
		const float W = DrawerSize.Y;
		const float H = DrawerSize.Z;
		const float T = PanelThickness;
		const float C = Clearance;

		Hinge->SetRelativeLocation(FVector::ZeroVector);

		// The drawer: an open-top box. MovingMesh is the front (+X), facing the player.
		ShapePlaceholderBox(MovingMesh, FVector(D * 0.5f - T * 0.5f, 0.0f, 0.0f), FVector(T, W, H), DrawerColor);
		ShapePlaceholderBox(DrawerParts[DrawerBottom], FVector(0.0f, 0.0f, -H * 0.5f + T * 0.5f), FVector(D, W, T), DrawerColor);
		ShapePlaceholderBox(DrawerParts[DrawerLeft], FVector(0.0f, -W * 0.5f + T * 0.5f, 0.0f), FVector(D, T, H), DrawerColor);
		ShapePlaceholderBox(DrawerParts[DrawerRight], FVector(0.0f, W * 0.5f - T * 0.5f, 0.0f), FVector(D, T, H), DrawerColor);
		ShapePlaceholderBox(DrawerParts[DrawerBack], FVector(-D * 0.5f + T * 0.5f, 0.0f, 0.0f), FVector(T, W, H), DrawerColor);

		// The inside of the drawer, between the panels.
		ContentsBox->SetRelativeLocation(FVector(0.0f, 0.0f, T * 0.5f));
		ContentsBox->SetBoxExtent(FVector(D * 0.5f - T, W * 0.5f - T, H * 0.5f - T * 0.5f));

		if (bPlaceholderCarcass)
		{
			// Flush with the drawer front, open at the front, a small clearance all round.
			const float OuterW = W + 2.0f * (C + T);
			const float CentreX = -C * 0.5f;
			ShapePlaceholderBox(FrameMesh, FVector(-D * 0.5f - C - T * 0.5f, 0.0f, 0.0f), FVector(T, OuterW, H + 2.0f * (C + T)), CarcassColor);
			ShapePlaceholderBox(CarcassParts[CarcassTop], FVector(CentreX, 0.0f, H * 0.5f + C + T * 0.5f), FVector(D + C, OuterW, T), CarcassColor);
			ShapePlaceholderBox(CarcassParts[CarcassBottom], FVector(CentreX, 0.0f, -(H * 0.5f + C + T * 0.5f)), FVector(D + C, OuterW, T), CarcassColor);
			ShapePlaceholderBox(CarcassParts[CarcassLeft], FVector(CentreX, -(W * 0.5f + C + T * 0.5f), 0.0f), FVector(D + C, T, H + 2.0f * C), CarcassColor);
			ShapePlaceholderBox(CarcassParts[CarcassRight], FVector(CentreX, W * 0.5f + C + T * 0.5f, 0.0f), FVector(D + C, T, H + 2.0f * C), CarcassColor);
		}
		else
		{
			ClearPlaceholderPart(FrameMesh);
			for (UStaticMeshComponent* Part : CarcassParts)
			{
				ClearPlaceholderPart(Part);
			}
		}
	}
	else
	{
		// Real art: MovingMesh, FrameMesh and ContentsBox are left exactly as the Blueprint sets them.
		for (UStaticMeshComponent* Part : DrawerParts)
		{
			ClearPlaceholderPart(Part);
		}
		for (UStaticMeshComponent* Part : CarcassParts)
		{
			ClearPlaceholderPart(Part);
		}
	}

	Super::OnConstruction(Transform);
}

void ADrawer::BeginPlay()
{
	Super::BeginPlay();

	if (bCarryContents)
	{
		GatherContents();
	}
}

void ADrawer::GatherContents()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Physics items (held items, pickups) are PhysicsBody; WorldDynamic catches anything else movable.
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DrawerContents), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, ContentsBox->GetComponentLocation(), ContentsBox->GetComponentQuat(),
		ObjectTypes, FCollisionShape::MakeBox(ContentsBox->GetScaledBoxExtent()), Params);

	// One actor can overlap through several components, so remember which we've handled.
	TSet<AActor*> Gathered;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Item = Overlap.GetActor();
		if (!Item || Item == this || Item->IsA<APawn>() || Gathered.Contains(Item))
		{
			continue;
		}

		// Only loose physics objects ride along. Something static or already attached elsewhere is left alone.
		UPrimitiveComponent* ItemRoot = Cast<UPrimitiveComponent>(Item->GetRootComponent());
		if (!ItemRoot || !ItemRoot->IsSimulatingPhysics())
		{
			continue;
		}

		// Physics must be off before attaching: a simulating body ignores its attachment and would stay behind.
		ItemRoot->SetSimulatePhysics(false);
		Item->AttachToComponent(Mover, FAttachmentTransformRules::KeepWorldTransform);
		Gathered.Add(Item);
	}
}

#undef LOCTEXT_NAMESPACE
