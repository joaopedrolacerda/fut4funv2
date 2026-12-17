using UnrealBuildTool;

public class fut4funEditorTarget : TargetRules
{
    public fut4funEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("fut4fun");
    }
}
