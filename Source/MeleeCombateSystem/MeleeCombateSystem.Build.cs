using UnrealBuildTool;

public class MeleeCombateSystem : ModuleRules
{
	public MeleeCombateSystem(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "EnhancedInput", "Niagara", "AIModule" });
	}
}
