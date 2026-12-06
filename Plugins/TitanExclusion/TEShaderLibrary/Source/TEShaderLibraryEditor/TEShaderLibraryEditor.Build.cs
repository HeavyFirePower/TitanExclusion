using UnrealBuildTool;

public class TEShaderLibraryEditor : ModuleRules
{
    public TEShaderLibraryEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "UnrealEd", "Slate", "SlateCore", "ToolMenus" });
    }
}
