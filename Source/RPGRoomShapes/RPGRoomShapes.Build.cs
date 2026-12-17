using UnrealBuildTool;

public class RPGRoomShapes : ModuleRules
{
	public RPGRoomShapes(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "RPGDungeonGen"
		});
	}
}
