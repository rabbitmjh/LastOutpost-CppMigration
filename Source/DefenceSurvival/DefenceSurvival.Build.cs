using UnrealBuildTool;

public class DefenceSurvival : ModuleRules
{
    public DefenceSurvival(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Niagara", "NavigationSystem", "InputCore", "SlateCore", "AnimGraphRuntime" });
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "EnhancedInput", "AIModule", "UMG" });
    }
}
