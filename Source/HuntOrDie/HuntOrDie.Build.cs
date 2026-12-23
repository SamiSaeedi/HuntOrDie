// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class HuntOrDie : ModuleRules
{
	public HuntOrDie(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"HuntOrDie",
			"HuntOrDie/Variant_Horror",
			"HuntOrDie/Variant_Horror/UI",
			"HuntOrDie/Variant_Shooter",
			"HuntOrDie/Variant_Shooter/AI",
			"HuntOrDie/Variant_Shooter/UI",
			"HuntOrDie/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
