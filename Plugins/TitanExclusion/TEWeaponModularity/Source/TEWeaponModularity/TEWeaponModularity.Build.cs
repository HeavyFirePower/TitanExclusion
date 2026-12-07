using UnrealBuildTool;

public class TEWeaponModularity : ModuleRules
{
    public TEWeaponModularity(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine"});
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] {"UnrealEd", "RenderCore", "RHI"});
        PrivateDependencyModuleNames.AddRange(new[] {"InputCore", "TEProceduralAnimation", "TEDualRenderOptics"});
    }
}
