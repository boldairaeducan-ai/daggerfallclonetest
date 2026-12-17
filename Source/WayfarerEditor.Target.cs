using UnrealBuildTool;
using System.Collections.Generic;

public class WayfarerEditorTarget : TargetRules
{
	public WayfarerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "Wayfarer", "RPGCore", "RPGWorld", "RPGBestiary", "RPGDungeonGen", "RPGSave", "RPGWorldMap", "RPGQuests", "RPGRoomShapes" });
	}
}
