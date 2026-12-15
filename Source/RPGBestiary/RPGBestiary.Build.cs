using UnrealBuildTool;

public class RPGBestiary : ModuleRules
{
	public RPGBestiary(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "RPGCore"
		});
	}
}
