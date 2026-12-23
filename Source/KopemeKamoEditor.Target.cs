using UnrealBuildTool;

public class KopemeKamoEditorTarget : TargetRules
{
	public KopemeKamoEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("KopemeKamo");
	}
}
