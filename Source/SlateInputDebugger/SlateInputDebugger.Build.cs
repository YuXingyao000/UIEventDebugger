using UnrealBuildTool;

public class SlateInputDebugger : ModuleRules
{
	public SlateInputDebugger(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"InputCore",
				"Slate",
				"SlateCore",
				"UMG"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"ApplicationCore",
				"EditorStyle",
				"Projects",
				"ToolMenus",
				"UnrealEd"
			}
		);
	}
}
