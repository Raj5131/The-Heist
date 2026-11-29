using UnrealBuildTool;

public class Heist : ModuleRules
{
	public Heist(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "ApplicationCore", "Slate", "SlateCore", "UMG", "EnhancedInput", "RenderCore", "RHI", "HairStrandsCore"
		});
	}
}
