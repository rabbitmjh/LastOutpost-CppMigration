using UnrealBuildTool;

public class DefenceSurvivalEditorTarget : TargetRules
{
    public DefenceSurvivalEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DefenceSurvival");
    }
}
