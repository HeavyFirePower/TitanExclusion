using UnrealBuildTool;
public class TEWaterSystem : ModuleRules
{
    public TEWaterSystem(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "PhysicsCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "Projects", "InputCore", "ProceduralMeshComponent", "Niagara", "RHI", "RenderCore", "Renderer" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
    }
}


