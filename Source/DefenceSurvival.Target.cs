using UnrealBuildTool;

public class DefenceSurvivalTarget : TargetRules
{
    public DefenceSurvivalTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DefenceSurvival");
    }
}
