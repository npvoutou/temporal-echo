// TemporalEcho.Build.cs
// Unreal Engine 5 Module Build File
// Add this to: Source/TemporalEcho/TemporalEcho.Build.cs

using UnrealBuildTool;

public class TemporalEcho : ModuleRules
{
    public TemporalEcho(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",       // UE5 Enhanced Input system
            "PhysicsCore",         // Physics handle component
            "Niagara",             // Echo particle trails
            "UMG",                 // HUD widgets
            "SlateCore",
            "Slate",
            
            "StateTreeModule",
            "GameplayStateTreeModule",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "NavigationSystem",
            "AIModule",
        });

        // Allow includes from Source root
        PublicIncludePaths.AddRange(new string[]
        {
            "TemporalEcho",
        });
    }
}
