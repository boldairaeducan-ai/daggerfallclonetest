using UnrealBuildTool;

public class Wayfarer : ModuleRules
{
	public Wayfarer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayAbilities", "GameplayTags", "RPGCore", "RPGWorld", "RPGWorldMap", "RPGDungeonGen", "RPGQuests", "RPGSave", "RPGRoomShapes"
		});
	}
}
