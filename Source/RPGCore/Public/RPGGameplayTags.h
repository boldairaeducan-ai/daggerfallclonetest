#pragma once

#include "NativeGameplayTags.h"

/**
 * Tags natifs du coeur RPG. Les compétences sont identifiées par tag :
 * on peut en ajouter sans toucher au code des systèmes qui les consomment.
 */
namespace RPGTags
{
	// Combat
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Blade);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Blunt);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Archery);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_HandToHand);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Block);
	// Magie
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Destruction);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Restoration);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Illusion);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Alteration);
	// Discrétion
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Lockpicking);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Sneak);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Pickpocket);
	// Corps
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Athletics);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Climbing);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Swimming);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Jumping);
	// Social
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Mercantile);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Etiquette);
	RPGCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Skill_Streetwise);

	/** Toutes les compétences connues, dans un ordre stable. */
	RPGCORE_API const TArray<FGameplayTag>& GetAllSkills();
}
