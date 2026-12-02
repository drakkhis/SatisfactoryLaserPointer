using UnrealBuildTool;

public class LaserPointerEditor : ModuleRules
{
	public LaserPointerEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		bLegacyPublicIncludePaths = false;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"Niagara",
			"LaserPointer"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"UnrealEd",
			"NiagaraEditor",
			"AssetRegistry",
			"AssetTools"
		});
	}
}
