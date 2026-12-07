using UnrealBuildTool;

public class HandheldWorld : ModuleRules
{
	public HandheldWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"InputCore",
			"GeometryCollectionEngine",
			"AnimGraphRuntime",
			"AssetRegistry",
			"NavigationSystem",
			"AIModule",
			"GameplayTasks",
			"SlateCore", "Slate", "UMG",
			"RenderCore",
			"CinematicCamera",
			"Foliage",
			"NetCore",
			"GameplayTags",
			"Json", "JsonUtilities"
		});

		// Needed for FInstanceData / UAbstractInstanceDataObject (lightweight buildable meshes)
		PublicDependencyModuleNames.AddRange(new string[] { "AbstractInstance" });

		PublicDependencyModuleNames.AddRange(new string[] { "DummyHeaders" });

		if (Target.Type == TargetRules.TargetType.Editor) {
			PublicDependencyModuleNames.AddRange(new string[] { "AnimGraph" });
		}
		PublicDependencyModuleNames.AddRange(new string[] { "FactoryGame", "SML" });
	}
}
