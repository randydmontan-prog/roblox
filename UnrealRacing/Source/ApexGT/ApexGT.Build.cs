using System.IO;
using UnrealBuildTool;

public class ApexGT : ModuleRules
{
	public ApexGT(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "Core"));
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer", "ProceduralMeshComponent" });
		PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "PhysicsCore", "AssetRegistry", "MeshDescription", "StaticMeshDescription", "RenderCore", "RHI" });
		// The simulation runs 1 kHz sub-steps; keep it fast in DebugGame too.
		OptimizeCode = CodeOptimization.Always;
	}
}
