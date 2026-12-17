using UnrealBuildTool;
using System.Collections.Generic;

public class WayfarerTarget : TargetRules
{
	public WayfarerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "Wayfarer", "RPGCore", "RPGWorld", "RPGBestiary", "RPGDungeonGen", "RPGSave", "RPGWorldMap", "RPGQuests", "RPGRoomShapes" });
	}
}
