using UnrealBuildTool;

public class Peak : ModuleRules
{
	public Peak(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
		PrivateDependencyModuleNames.Add("Sockets"); // motion from a phone
		PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription" }); // bodies are shaped at start-up
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// DualSense and DualShock 4 motion sensors are read straight from the HID driver.
			PublicSystemLibraries.AddRange(new[] { "hid.lib", "setupapi.lib" });
		}
	}
}
