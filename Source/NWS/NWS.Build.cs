using UnrealBuildTool;

public class NWS : ModuleRules
{
	public NWS(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"ApplicationCore",
			"EnhancedInput",
			"HTTP",
			"Json",
			"JsonUtilities",
			"DeveloperSettings",
			"Slate",
			"SlateCore",
			"OnlineBase",
			"OnlineSubsystem"
		});
	}
}
