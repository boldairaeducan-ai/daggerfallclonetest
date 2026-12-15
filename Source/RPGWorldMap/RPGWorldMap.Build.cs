using UnrealBuildTool;

public class RPGWorldMap : ModuleRules
{
	public RPGWorldMap(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "RPGCore", "RPGWorld", "RPGBestiary", "RPGDungeonGen", "RPGSave"
		});
	}
}
