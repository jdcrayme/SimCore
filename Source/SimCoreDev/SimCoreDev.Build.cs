// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SimCoreDev : ModuleRules
{
	public SimCoreDev(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine",
			"GameplayMessageRuntime", "SimCore", "GameplayMessageRuntime"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			
		});
	}
}
