using UnrealBuildTool;

public class TETechnicalArt : ModuleRules
{
    public TETechnicalArt(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "AssetRegistry", "ContentBrowser", "ContentBrowserData",
            "Slate", "SlateCore", "ToolMenus", "InputCore", "Json", "ImageCore", "RenderCore", "MeshDescription", "StaticMeshDescription", "MeshConversion",
            "LibTiff", "zlib", "LibJpegTurbo"
        });
    }
}
