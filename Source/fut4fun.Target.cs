using UnrealBuildTool;

public class fut4funTarget : TargetRules
{
    public fut4funTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("fut4fun");
    }
}
