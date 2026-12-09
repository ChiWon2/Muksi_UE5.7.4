// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Muksi : ModuleRules
{
    public Muksi(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "GameplayTags",
            "UMG",
            "CommonInput",
            "CommonUI",
            "AIModule",
            "AssetRegistry",
            "PropertyPath",
            "NavigationSystem",
            "StructUtils",
            "Landscape",
            "Niagara",
            "NiagaraUIRenderer",
            "LevelSequence",
            "MovieScene",
            "MovieSceneTracks"
        });
        
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "CinematicCamera",
            "RenderCore",
            "RHI"
        });
        
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new string[]
            {
                "UnrealEd",
                "BlueprintGraph",
                "Kismet",
                "KismetCompiler"
            });
        }

        // Uncomment if you are using Slate UI
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Slate",
            "SlateCore"
        });

        // Uncomment if you are using online features
        // PrivateDependencyModuleNames.Add("OnlineSubsystem");

        // To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
    }
}