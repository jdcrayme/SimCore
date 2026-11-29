// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SimCoreDev : ModuleRules
{
	public SimCoreDev(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine",
			// Test-local native gameplay tags (UE_DEFINE_GAMEPLAY_TAG).
			"GameplayTags",
			"SimCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			
		});
	}
}
