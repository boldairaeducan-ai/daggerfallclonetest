using UnrealBuildTool;

public class RPGWorldGen : ModuleRules
{
	public RPGWorldGen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayTags", "RPGCore"
		});
	}
}
