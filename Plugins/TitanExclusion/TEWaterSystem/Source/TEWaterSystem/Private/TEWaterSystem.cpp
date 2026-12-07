#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"
class FTEWaterSystemModule final : public IModuleInterface
{
  public:
    void StartupModule() override
    {
        const FString VirtualPath = TEXT("/Plugin/TEWaterSystem");
        if (!AllShaderSourceDirectoryMappings().Contains(VirtualPath))
        {
            const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("TEWaterSystem"));
            check(Plugin.IsValid());
            AddShaderSourceDirectoryMapping(VirtualPath, FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders")));
        }
    }
};
IMPLEMENT_MODULE(FTEWaterSystemModule, TEWaterSystem)
