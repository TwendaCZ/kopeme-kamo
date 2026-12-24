using UnrealBuildTool;

public class KopemeKamo : ModuleRules
{
	public KopemeKamo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "NetCore", "PhysicsCore",
			"Slate", "SlateCore", "ProceduralMeshComponent", "Sockets",
			"OnlineSubsystem", "OnlineSubsystemUtils", "ApplicationCore", "RenderCore"
		});
		DynamicallyLoadedModuleNames.AddRange(new string[] { "OnlineSubsystemSteam", "SteamSockets" });
		// Steam potrebuje vedle exe vedet cislo aplikace (480 = verejna testovaci aplikace Valve)
		if (Target.Type == TargetType.Game) RuntimeDependencies.Add("$(TargetOutputDir)/steam_appid.txt", "$(ProjectDir)/Tools/steam_appid.txt", StagedFileType.NonUFS);
	}
}
