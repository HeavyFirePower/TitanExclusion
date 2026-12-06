#include "Modules/ModuleManager.h"
#include "AuditText.h"
#include "STitanAssetAuditWindow.h"
#include "ContentBrowserMenuContexts.h"
#include "ToolMenus.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Styling/AppStyle.h"
#include "HAL/IConsoleManager.h"

namespace
{
const FName TabId("TitanAssetAudit");
}
class FTETechnicalArtModule : public IModuleInterface
{
    TWeakPtr<STitanAssetAuditWindow> Panel;
    IConsoleObject* OpenCommand=nullptr;
    void Show()
    {
        FGlobalTabmanager::Get()->TryInvokeTab(TabId);
    }
    void Scan(const TArray<FString>& Folders,const TArray<FAssetData>& Assets)
    {
        Show();
        if (auto W=Panel.Pin()) W->Scan(Folders,Assets);
    }
    TSharedRef<SDockTab> Spawn(const FSpawnTabArgs&)
    {
        auto W=SNew(STitanAssetAuditWindow);
        Panel=W;
        UE_LOG(LogTemp,Display,TEXT("TitanAssetAudit Slate tab spawned"));
        return SNew(SDockTab).Label(AuditText::Title()).TabRole(ETabRole::NomadTab)[W];
    }
    void Menus()
    {
        FToolMenuOwnerScoped Owner(this);
        auto* Menus=UToolMenus::Get();
        FUIAction Open(FExecuteAction::CreateRaw(this,&FTETechnicalArtModule::Show));
        auto Icon=FSlateIcon(FAppStyle::GetAppStyleSetName(),"Icons.Search");
        auto& Tools=Menus->ExtendMenu("LevelEditor.MainMenu.Tools")->FindOrAddSection("TitanExclusion");
        Tools.AddSubMenu("TitanExclusion",FText::FromString(TEXT("TitanExclusion")),AuditText::Title(),
            FNewToolMenuDelegate::CreateLambda([Open,Icon](UToolMenu* M){
                M->AddSection("AssetAudit").AddMenuEntry("OpenTitanAssetAudit",AuditText::Title(),AuditText::Title(),Icon,Open);
            }));
        auto& Bar=Menus->ExtendMenu("LevelEditor.LevelEditorToolBar.User")->FindOrAddSection("TitanExclusion");
        Bar.AddEntry(FToolMenuEntry::InitToolBarButton("TitanAssetAudit",Open,AuditText::Title(),AuditText::Title(),Icon));
        Menus->ExtendMenu("ContentBrowser.AssetContextMenu")->FindOrAddSection("TitanExclusion").AddDynamicEntry("TitanSendAssets",
            FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& S){
                if (auto* C=S.FindContext<UContentBrowserAssetContextMenuContext>())
                {
                    const auto Assets=C->SelectedAssets;
                    S.AddMenuEntry("SendAssets",AuditText::Send(),AuditText::Title(),FSlateIcon(),FUIAction(FExecuteAction::CreateLambda([this,Assets](){Scan({},Assets);})));
                }
            }));
        Menus->ExtendMenu("ContentBrowser.FolderContextMenu")->FindOrAddSection("TitanExclusion").AddDynamicEntry("TitanSendFolders",
            FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& S){
                if (auto* C=S.FindContext<UContentBrowserFolderContext>())
                {
                    const auto Folders=C->GetSelectedPackagePaths();
                    S.AddMenuEntry("SendFolders",AuditText::Send(),AuditText::Title(),FSlateIcon(),FUIAction(FExecuteAction::CreateLambda([this,Folders](){Scan(Folders,{});})));
                }
            }));
    }
public:
    void StartupModule() override
    {
        AuditText::RegisterTranslations();
        if (IsRunningCommandlet()) return;
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,FOnSpawnTab::CreateRaw(this,&FTETechnicalArtModule::Spawn))
            .SetDisplayName(AuditText::Title()).SetMenuType(ETabSpawnerMenuType::Hidden);
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this,&FTETechnicalArtModule::Menus));
        OpenCommand=IConsoleManager::Get().RegisterConsoleCommand(TEXT("Titan.AssetAudit.Open"),TEXT("Open Titan asset audit"),
            FConsoleCommandDelegate::CreateRaw(this,&FTETechnicalArtModule::Show),ECVF_Default);
    }
    void ShutdownModule() override
    {
        if (IsRunningCommandlet()) return;
        if (OpenCommand) IConsoleManager::Get().UnregisterConsoleObject(OpenCommand);
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        if (auto Tab=FGlobalTabmanager::Get()->FindExistingLiveTab(TabId)) Tab->RequestCloseTab();
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
    }
};
IMPLEMENT_MODULE(FTETechnicalArtModule,TETechnicalArt)
