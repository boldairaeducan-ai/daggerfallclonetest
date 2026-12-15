#include "RPGGameplayTags.h"

namespace RPGTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Blade,       "Skill.Combat.Blade",       "Armes tranchantes");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Blunt,       "Skill.Combat.Blunt",       "Armes contondantes");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Archery,     "Skill.Combat.Archery",     "Tir à l'arc");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_HandToHand,  "Skill.Combat.HandToHand",  "Mains nues");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Block,       "Skill.Combat.Block",       "Parade");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Destruction, "Skill.Magic.Destruction",  "Magie offensive");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Restoration, "Skill.Magic.Restoration",  "Soins");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Illusion,    "Skill.Magic.Illusion",     "Illusion");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Alteration,  "Skill.Magic.Alteration",   "Altération (lévitation, respiration aquatique...)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Lockpicking, "Skill.Stealth.Lockpicking","Crochetage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Sneak,       "Skill.Stealth.Sneak",      "Discrétion");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Pickpocket,  "Skill.Stealth.Pickpocket", "Vol à la tire");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Athletics,   "Skill.Body.Athletics",     "Course et endurance");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Climbing,    "Skill.Body.Climbing",      "Escalade");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Swimming,    "Skill.Body.Swimming",      "Nage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Jumping,     "Skill.Body.Jumping",       "Saut");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Mercantile,  "Skill.Social.Mercantile",  "Marchandage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Etiquette,   "Skill.Social.Etiquette",   "Étiquette (noblesse, temples)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Skill_Streetwise,  "Skill.Social.Streetwise",  "Débrouille (bas-fonds)");

	const TArray<FGameplayTag>& GetAllSkills()
	{
		static const TArray<FGameplayTag> Skills =
		{
			Skill_Blade, Skill_Blunt, Skill_Archery, Skill_HandToHand, Skill_Block,
			Skill_Destruction, Skill_Restoration, Skill_Illusion, Skill_Alteration,
			Skill_Lockpicking, Skill_Sneak, Skill_Pickpocket,
			Skill_Athletics, Skill_Climbing, Skill_Swimming, Skill_Jumping,
			Skill_Mercantile, Skill_Etiquette, Skill_Streetwise
		};
		return Skills;
	}
}
