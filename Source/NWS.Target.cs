using UnrealBuildTool;
using System.Collections.Generic;

public class NWSTarget : TargetRules
{
	public NWSTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("NWS");
	}
}
