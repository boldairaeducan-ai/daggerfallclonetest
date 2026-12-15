using UnrealBuildTool;

public class RPGSave : ModuleRules
{
	public RPGSave(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "RPGCore"
		});
	}
}
