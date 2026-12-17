using UnrealBuildTool;
public class fut4fun : ModuleRules
{
    public fut4fun(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicIncludePaths.Add(ModuleDirectory);
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG",
            "Slate", "SlateCore", "CinematicCamera", "CommonUI", "PhysicsCore",
            "AnimGraphRuntime", "AudioMixer"
        });
        PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "HTTP", "Json", "JsonUtilities", "Sockets", "Networking", "EngineSettings" });
        // The browser build has no WebSocketNetworking plugin: rooms stay native-only for now.
        bool bWeb = Target.Platform.ToString() == "Wasm";
        if (!bWeb) PrivateDependencyModuleNames.Add("WebSocketNetworking");
        PublicDefinitions.Add("FUT_WEB=" + (bWeb ? "1" : "0"));
        if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.AddRange(new[] { "wintrust.lib", "crypt32.lib" });
    }
}

