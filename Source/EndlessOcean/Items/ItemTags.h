#pragma once

#include "NativeGameplayTags.h"

/**
 * Gameplay tags defined in C++ ("native" tags). A gameplay tag is a hierarchical name like "Ammo.SPP1" that the
 * engine registers once and compares cheaply. Defining them in code means typos are compile errors and no config
 * file has to be edited by hand. They still appear in every tag picker in the editor.
 *
 * Unity comparison: like a set of string constants, but registered with the engine, hierarchical
 * ("Ammo" matches "Ammo.SPP1"), and selectable from dropdowns.
 */
namespace EndlessOceanTags
{
	/** Rounds for the SPP-1 underwater pistol. */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo_SPP1);

	/** Torch batteries. Counted in the ammo pouch like rounds ("Ammo" here means any counted consumable for an item). */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo_Battery);

	/** Parent of every key. Doors' RequiredKey pickers only show tags under it. Add real keys (Key.EngineRoom) in Project Settings. */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Key);

	/** A key for testing locked doors in test maps. */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Key_Test);

	/** Player voice line: hurt. */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Voice_Pain);

	/** Player voice line: straining (climbing out of water, swinging the wrench). */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Voice_Effort);

	/** Player voice line: a sharp intake of breath (a scare, surfacing). */
	ENDLESSOCEAN_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Voice_Gasp);
}
