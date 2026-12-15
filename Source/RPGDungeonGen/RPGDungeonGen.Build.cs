using UnrealBuildTool;

public class RPGDungeonGen : ModuleRules
{
	public RPGDungeonGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "NavigationSystem", "RPGCore", "RPGBestiary"
		});
	}
}
