using UnrealBuildTool;

public class LaserPointer : ModuleRules
{
	public LaserPointer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		bLegacyPublicIncludePaths = false;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"DummyHeaders",
			"FactoryGame",
			"SML",
			"EnhancedInput",
			"SlateCore"
		});
	}
}
