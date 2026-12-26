using UnrealBuildTool;

public class Peak : ModuleRules
{
	public Peak(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
		PrivateDependencyModuleNames.Add("Sockets"); // motion from a phone
		PrivateDependencyModuleNames.Add("ApplicationCore"); // the clipboard, for tuned values
		// Guns and people are generated and turned into static meshes at start-up.
		PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription", "RenderCore", "RHI" });
		PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore" }); // sharp letters at every size
		PrivateDependencyModuleNames.Add("AudioMixer"); // the compressor and limiter for the sum of all sounds
		PrivateDependencyModuleNames.Add("NNE"); // runs the motion model of the invaders
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// DualSense and DualShock 4 motion sensors are read straight from the HID driver.
			PublicSystemLibraries.AddRange(new[] { "hid.lib", "setupapi.lib" });
			PublicSystemLibraries.Add("dxgi.lib"); // tells the tour how much video memory the game holds
		}
	}
}
