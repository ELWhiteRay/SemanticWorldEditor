// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.IO;

public class SemanticWorldEditor : ModuleRules
{
    public SemanticWorldEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        bEnableExceptions = true;
        PrivateIncludePaths.Add(ModuleDirectory);

        string YamlDirectory = @"D:\Users\Diplome_Unreal\vcpkg\installed\x64-windows-static-md";
        PrivateIncludePaths.Add(Path.Combine(YamlDirectory, "include"));
        PublicAdditionalLibraries.Add(Path.Combine(YamlDirectory, "lib", "yaml-cpp.lib"));
        PrivateDefinitions.Add("YAML_CPP_STATIC_DEFINE");

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Slate", "SlateCore"
        });

        PrivateDependencyModuleNames.AddRange(new string[] { "ImageCore" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("DesktopPlatform");

        // Uncomment if you are using Slate UI
        // PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

        // Uncomment if you are using online features
        // PrivateDependencyModuleNames.Add("OnlineSubsystem");

        // To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
    }
}
