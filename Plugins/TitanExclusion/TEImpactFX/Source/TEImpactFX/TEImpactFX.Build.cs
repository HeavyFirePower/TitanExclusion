using UnrealBuildTool;

public class TEImpactFX : ModuleRules
{
    public TEImpactFX(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "PhysicsCore" });
        PrivateDependencyModuleNames.Add("Niagara");
    }
}
