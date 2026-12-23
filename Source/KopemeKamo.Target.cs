using UnrealBuildTool;

public class KopemeKamoTarget : TargetRules
{
	public KopemeKamoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KopemeKamo");
	}
}
