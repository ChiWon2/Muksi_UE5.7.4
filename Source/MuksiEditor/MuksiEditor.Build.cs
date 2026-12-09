using UnrealBuildTool;

public class MuksiEditor : ModuleRules
{
    public MuksiEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "Muksi",
            "UnrealEd",
            "BlueprintGraph",
            "Kismet",
            "KismetCompiler"
        });
    }
}