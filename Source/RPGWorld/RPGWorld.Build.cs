using UnrealBuildTool;

public class RPGWorld : ModuleRules
{
	public RPGWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "RPGCore"
		});
	}
}
