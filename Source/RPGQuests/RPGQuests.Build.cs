using UnrealBuildTool;

public class RPGQuests : ModuleRules
{
	public RPGQuests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "RPGCore", "RPGWorld", "RPGWorldMap", "RPGSave"
		});
	}
}
