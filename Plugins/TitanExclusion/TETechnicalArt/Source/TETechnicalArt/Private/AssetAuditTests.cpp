#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AuditText.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageUtils.h"
#include "STitanAssetAuditWindow.h"
#include "ToolMenus.h"
#include "ContentBrowserMenuContexts.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Engine/Texture2D.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "Subsystems/EditorAssetSubsystem.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "Misc/ScopeExit.h"
#include "TitanAuditChecks.h"
#include "Engine/StaticMesh.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/Material.h"
#include "EditorFramework/AssetImportData.h"
#include "Misc/CommandLine.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
TSharedPtr<SWidget> FindPanelText(const TSharedRef<SWidget>& Widget,const TCHAR* Prefix)
{
    if (Widget->GetType()=="STextBlock" && StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString().StartsWith(Prefix))
        return Widget;
    FChildren* Children=Widget->GetChildren();
    for (int32 Index=0; Index<Children->Num(); ++Index)
        if (auto Found=FindPanelText(Children->GetChildAt(Index),Prefix)) return Found;
    return nullptr;
}

TSharedPtr<SWidget> FindPanelControl(const TSharedRef<SWidget>& Panel,const TCHAR* Label,FName TypeOrTag)
{
    for (auto Widget=FindPanelText(Panel,Label); Widget; Widget=Widget->GetParentWidget())
    {
        if (Widget->GetType()==TypeOrTag || Widget->GetTag()==TypeOrTag) return Widget;
    }
    return nullptr;
}

bool BuildTestTriangle(UStaticMesh& Mesh,UMaterialInterface* Material,bool Weighted)
{
    Mesh.GetStaticMaterials().Add(FStaticMaterial(Material,"Surface","Surface"));
    FMeshDescription Desc;
    FStaticMeshAttributes(Desc).Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Desc);
    Builder.SetNumUVLayers(1);
    FVertexInstanceID Corners[3];
    for (int I=0;I<3;++I)
    {
        const FVector Pos(I==1 ? 100 : 0,I==2 ? 100 : 0,0);
        Corners[I]=Builder.AppendInstance(Builder.AppendVertex(Pos));
        Builder.SetInstanceTangentSpace(Corners[I],FVector::UpVector,FVector::ForwardVector,1);
        Builder.SetInstanceUV(Corners[I],FVector2D(Pos.X,Pos.Y)/100);
        Builder.SetInstanceColor(Corners[I],FVector4f(Weighted ? I*.5f : 1.f,1,1,1));
    }
    Builder.AppendTriangle(Corners[0],Corners[1],Corners[2],Builder.AppendPolygonGroup("Surface"));
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild=true; Params.bAllowCpuAccess=true; Params.bCommitMeshDescription=false; Params.bMarkPackageDirty=false;
    return Mesh.BuildFromMeshDescriptions({&Desc},Params);
}

void CapturePanel(FAutomationTestBase& Test,const TSharedRef<SWidget>& Widget,const FString& Name)
{
    TArray<FColor> Pixels;
    FIntVector Size;
    const bool Captured=FSlateApplication::Get().TakeScreenshot(Widget,Pixels,Size);
    if (!Test.TestTrue(TEXT("Capture the rendered audit tab"),Captured && Size.X>0 && Size.Y>0)) return;
    TArray64<uint8> Png;
    FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Png);
    const FString Dir=FPaths::ProjectIntermediateDir()/TEXT("AssetAuditValidation/Localization");
    IFileManager::Get().MakeDirectory(*Dir,true);
    Test.TestTrue(TEXT("Save the panel screenshot"),FFileHelper::SaveArrayToFile(Png,*(Dir/(Name+TEXT(".png")))));
}

bool ClickPanelButton(const TSharedRef<SWidget>& Panel,const TCHAR* Label)
{
    auto Button=StaticCastSharedPtr<SButton>(FindPanelControl(Panel,Label,"SButton"));
    if (!Button) return false;
    Button->SimulateClick();
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanAuditLanguageTest,"TitanExclusion.AssetAudit.Localization",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanAuditLanguageTest::RunTest(const FString&)
{
    struct FEntry { FText Text; const TCHAR* English; const TCHAR* Chinese; };
    const FEntry Entries[]={
#define AUDIT_ENTRY(Key, English, Chinese) {AuditText::Key(),TEXT(English),TEXT(Chinese)},
#include "AuditTextEntries.inl"
#undef AUDIT_ENTRY
    };
    auto& I18N=FInternationalization::Get();
    const FString Original=I18N.GetCurrentCulture()->GetName();
    ON_SCOPE_EXIT { I18N.SetCurrentLanguage(Original); FTextLocalizationManager::Get().WaitForAsyncTasks(); };
    for (const TCHAR* Culture : {TEXT("en"),TEXT("zh-Hans"),TEXT("zh-Hant"),TEXT("fr")})
    {
        if (!TestTrue(Culture,I18N.SetCurrentLanguage(Culture))) return false;
        FTextLocalizationManager::Get().WaitForAsyncTasks();
        const bool Chinese=I18N.GetCurrentCulture()->GetName().StartsWith(TEXT("zh"));
        for (const auto& Entry : Entries)
            TestEqual(FString(Culture)+TEXT(" / ")+Entry.English,Entry.Text.ToString(),FString(Chinese ? Entry.Chinese : Entry.English));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanAuditWindowTest,"TitanExclusion.AssetAudit.Window",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanAuditWindowTest::RunTest(const FString&)
{
    const TPair<FName,FName> Entries[]={
        {"LevelEditor.MainMenu.Tools","TitanExclusion"},
        {"LevelEditor.LevelEditorToolBar.User","TitanAssetAudit"},
        {"ContentBrowser.AssetContextMenu","TitanSendAssets"},
        {"ContentBrowser.FolderContextMenu","TitanSendFolders"}};
    for (auto& Pair : Entries)
    {
        auto* Menu=UToolMenus::Get()->FindMenu(Pair.Key);
        auto* Section=Menu ? Menu->FindSection("TitanExclusion") : nullptr;
        TestTrue(Pair.Key.ToString(), Section && Section->FindEntry(Pair.Value));
    }
    auto CheckContextMenu=[this](FName MenuName,FName DynamicEntry,UObject* Context,FName EntryName)
    {
        auto* Menus=UToolMenus::Get();
        auto* Source=Menus->FindMenu(MenuName);
        auto* SourceSection=Source ? Source->FindSection("TitanExclusion") : nullptr;
        const auto* Callback=SourceSection ? SourceSection->FindEntry(DynamicEntry) : nullptr;
        if (!TestNotNull(TEXT("Registered Content Browser extension"),Callback)) return;
        // Run the real extension without constructing other plugins' menus against a synthetic browser.
        const FName TestMenu("TitanAssetAuditLocalizationTest");
        Menus->RegisterMenu(TestMenu)->AddSection("TitanExclusion").AddEntry(*Callback);
        ON_SCOPE_EXIT { Menus->RemoveMenu(TestMenu); };
        UToolMenu* Menu=Menus->GenerateMenu(TestMenu,FToolMenuContext(Context));
        auto* Section=Menu ? Menu->FindSection("TitanExclusion") : nullptr;
        const auto* Entry=Section ? Section->FindEntry(EntryName) : nullptr;
        TestTrue(MenuName.ToString(),Entry && Entry->Label.Get().EqualTo(AuditText::Send()));
    };
    auto* AssetContext=NewObject<UContentBrowserAssetContextMenuContext>();
    AssetContext->SelectedAssets.Add(FAssetData(LoadObject<UMaterialInterface>(nullptr,
        TEXT("/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Env.M_Master_Substrate_Env"))));
    AssetContext->CommonClass=UMaterial::StaticClass();
    CheckContextMenu("ContentBrowser.AssetContextMenu","TitanSendAssets",AssetContext,"SendAssets");
    auto* FolderContext=NewObject<UContentBrowserFolderContext>();
    FolderContext->SelectedPackagePaths.Add(TEXT("/Game/Environment"));
    FolderContext->NumAssetPaths=1;
    CheckContextMenu("ContentBrowser.FolderContextMenu","TitanSendFolders",FolderContext,"SendFolders");
    auto Tab=FGlobalTabmanager::Get()->TryInvokeTab(FTabId("TitanAssetAudit"));
    if (!TestTrue(TEXT("Dock tab opens"),Tab.IsValid())) return false;
    auto Widget=Tab->GetContent();
    FString ExpectedCulture;
    if (FParse::Value(FCommandLine::Get(),TEXT("TitanAuditCulture="),ExpectedCulture))
        TestTrue(TEXT("Editor started in the requested language"),FInternationalization::Get().GetCurrentCulture()->GetName().StartsWith(ExpectedCulture));
    TestEqual(TEXT("Native audit panel"),Widget->GetType(),FName("STitanAssetAuditWindow"));
    if (!TestTrue(TEXT("Click full scan with Legacy excluded"),ClickPanelButton(Widget,*AuditText::ScanAll().ToString()))) return false;
    const double Deadline=FPlatformTime::Seconds()+120.0;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Widget,Deadline]()
    {
        if (!FindPanelText(Widget,*AuditText::ScanComplete().ToString()))
        {
            if (FPlatformTime::Seconds()<Deadline) return false;
            AddError(TEXT("Full scan did not finish in the Slate panel."));
            return true;
        }
        auto Toggle=StaticCastSharedPtr<SCheckBox>(FindPanelControl(Widget,*AuditText::ShowInfo().ToString(),"SCheckBox"));
        auto List=StaticCastSharedPtr<SListView<FAuditRowPtr>>(FindPanelControl(Widget,*AuditText::Finding().ToString(),"TitanAuditResults"));
        if (!TestTrue(TEXT("INFO checkbox and results list are present"),Toggle.IsValid() && List.IsValid())) return true;
        auto ShowsInfo=[&](){return List->GetItems().ContainsByPredicate([](const FAuditRowPtr& R){return R->Status==EAuditStatus::Info;});};
        TestFalse(TEXT("Manual INFO is hidden by default"),Toggle->IsChecked() || ShowsInfo());
        Toggle->ToggleCheckedState();
        TestTrue(TEXT("Checking INFO exposes actual manual rows"),ShowsInfo());
        TestFalse(TEXT("The default full scan excludes the sandbox package"),List->GetItems().ContainsByPredicate([](const FAuditRowPtr& R){
            return R->Asset.PackageName==FName("/Game/Maps/TestMaps");
        }));
        Toggle->ToggleCheckedState();
        TestFalse(TEXT("Unchecking INFO hides the rows again"),ShowsInfo());
        if (FParse::Param(FCommandLine::Get(),TEXT("TitanAuditCapture")))
            CapturePanel(*this,Widget,FInternationalization::Get().GetCurrentCulture()->GetName());
        return true;
    }));

    // Switch the editor language with the tab open and a completed audit still in the list.
    const FString Original=FInternationalization::Get().GetCurrentCulture()->GetName();
    const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("TitanAuditCapture"));
    const auto Window=FSlateApplication::Get().FindWidgetWindow(Widget);
    const FVector2D OriginalSize=Window ? FVector2D(Window->GetClientSizeInScreen()) : FVector2D::ZeroVector;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Widget,Original,Window,Capture]()
    {
        const auto List=StaticCastSharedPtr<SListView<FAuditRowPtr>>(FindPanelControl(Widget,*AuditText::Finding().ToString(),"TitanAuditResults"));
        if (!TestTrue(TEXT("Audit results available before language change"),List.IsValid())) return true;
        for (const auto& Row : List->GetItems())
        {
            if (Row->Status==EAuditStatus::Warn) { List->RequestScrollIntoView(Row); break; }
        }
        if (Window && Capture) Window->Resize(FVector2D(680,600));
        FInternationalization::Get().SetCurrentLanguage(Original.StartsWith(TEXT("zh")) ? TEXT("en") : TEXT("zh-Hans"));
        FTextLocalizationManager::Get().WaitForAsyncTasks();
        return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Widget,Tab,Original,Window,OriginalSize,Capture,Deadline]()
    {
        if (!FindPanelText(Widget,*AuditText::ScanComplete().ToString()) && FPlatformTime::Seconds()<Deadline) return false;
        ON_SCOPE_EXIT
        {
            FInternationalization::Get().SetCurrentLanguage(Original);
            FTextLocalizationManager::Get().WaitForAsyncTasks();
            if (Window && Capture) Window->Resize(OriginalSize);
        };
        TestEqual(TEXT("Open tab title follows the editor language"),Tab->GetTabLabel().ToString(),AuditText::Title().ToString());
        for (FText Label : {AuditText::ScanAll(),AuditText::ScanPaths(),AuditText::ScanFolders(),AuditText::SafeFixes(),
            AuditText::ExportReport(),AuditText::IncludeLegacy(),AuditText::ShowInfo(),AuditText::AllStatuses(),
            AuditText::AllCategories(),AuditText::Status(),AuditText::Rule(),AuditText::Asset(),AuditText::Path(),
            AuditText::Finding(),AuditText::Action(),AuditText::ScanComplete()})
        {
            TestTrue(Label.ToString(),FindPanelText(Widget,*Label.ToString()).IsValid());
        }
        auto* Bar=UToolMenus::Get()->FindMenu("LevelEditor.LevelEditorToolBar.User");
        auto* Section=Bar ? Bar->FindSection("TitanExclusion") : nullptr;
        const auto* Entry=Section ? Section->FindEntry("TitanAssetAudit") : nullptr;
        TestTrue(TEXT("Registered toolbar label follows the editor language"),
            Entry && Entry->Label.Get().EqualTo(AuditText::Title()));
        const auto List=StaticCastSharedPtr<SListView<FAuditRowPtr>>(FindPanelControl(Widget,*AuditText::Finding().ToString(),"TitanAuditResults"));
        if (TestTrue(TEXT("Previously scanned rows remain in the open tab"),List && !List->GetItems().IsEmpty()))
        {
            const bool Chinese=FInternationalization::Get().GetCurrentCulture()->GetName().StartsWith(TEXT("zh"));
            for (const auto& Row : List->GetItems())
            {
                if (Row->Rule==7 && Row->Asset.AssetName=="SM_Adobe_Wall_02")
                    TestTrue(TEXT("Existing formatted measurement is translated"),Row->Message.ToString().Contains(
                        Chinese ? TEXT("面积加权") : TEXT("Area-weighted")));
            }
        }
        if (Capture) CapturePanel(*this,Widget,FInternationalization::Get().GetCurrentCulture()->GetName()+TEXT("-narrow"));
        return true;
    }));
    // Export in the original language once the live-switch check has restored it.
    if (FParse::Param(FCommandLine::Get(),TEXT("TitanAuditExportReport")))
    {
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Widget]()
        {
            TestTrue(TEXT("Click report export"),ClickPanelButton(Widget,*AuditText::ExportReport().ToString()));
            return true;
        }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanAuditCalibrationTest,"TitanExclusion.AssetAudit.Rules02And09",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanAuditCalibrationTest::RunTest(const FString&)
{
    const FString Folder=TEXT("/Game/TitanAuditTest")+FGuid::NewGuid().ToString(EGuidFormats::Digits)+TEXT("/Textures/");
    const TPair<FString,EAuditStatus> Names[]={
        {TEXT("T_FortStoneWall_01_BC"),EAuditStatus::Pass}, {TEXT("T_MudPlaster_01_N"),EAuditStatus::Pass},
        {TEXT("T_Noise_Pack_01_Mask"),EAuditStatus::Pass}, {TEXT("T_Adobe_Wall_02_DirtMask"),EAuditStatus::Pass},
        {TEXT("T_Stone_Panel_Mask"),EAuditStatus::Pass}, {TEXT("T_Stone_01_H"),EAuditStatus::Warn},
        {TEXT("T_Stone_1_BC"),EAuditStatus::Fail}, {TEXT("T_Stone_001_N"),EAuditStatus::Fail},
        {TEXT("T_Stone_Panel_Bad_Mask"),EAuditStatus::Fail}, {TEXT("T_Stone_01_Height"),EAuditStatus::Fail},
        {TEXT("T_Wpn_Panel_BC"),EAuditStatus::Fail}, {TEXT("T_Env_1_H"),EAuditStatus::Fail}
    };
    TArray<FAssetData> Selected;
    TArray<UTexture2D*> Textures;
    ON_SCOPE_EXIT
    {
        for (auto* Texture : Textures)
        {
            Texture->ClearFlags(RF_Public | RF_Standalone);
            Texture->MarkAsGarbage();
        }
    };
    for (const auto& Example : Names)
    {
        auto* Texture=NewObject<UTexture2D>(CreatePackage(*(Folder+Example.Key)),*Example.Key,RF_Public | RF_Transient);
        Textures.Add(Texture);
        Selected.Emplace(Texture);
    }
    FTitanAudit Audit;
    FText Error;
    if (!TestTrue(TEXT("Scan in-memory naming cases"),Audit.Begin({},Selected,Error))) return false;
    while (Audit.Pending()) Audit.Step();
    for (const auto& Example : Names)
        TestTrue(Example.Key,Audit.Rows.ContainsByPredicate([&](const FAuditRowPtr& Row){
            return Row->Rule==2 && Row->Asset.AssetName==FName(*Example.Key) && Row->Status==Example.Value;
        }));

    auto* Texture=Textures[0];
    TArray<FAuditRowPtr> Rows;
    FTitanAssetChecks Checks{Selected[0],Rows};
    auto NoSourceFinding=[&](){
        Rows.Reset();
        Checks.Texture(*Texture);
        return !Rows.ContainsByPredicate([](const FAuditRowPtr& R){return R->Rule==9;});
    };
    Texture->AssetImportData=nullptr;
    TestTrue(TEXT("No import data skips Rule 09"),NoSourceFinding());
    Texture->AssetImportData=NewObject<UAssetImportData>(Texture);
    TestTrue(TEXT("Empty import record skips Rule 09"),NoSourceFinding());
    const FString Missing=FPaths::ProjectIntermediateDir()/FGuid::NewGuid().ToString()+TEXT(".png");
    Texture->AssetImportData->SetSourceFiles({FAssetImportInfo::FSourceFile(Missing)});
    TestTrue(TEXT("Missing recorded file skips Rule 09"),NoSourceFinding());
    const FString Existing=FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
    Texture->AssetImportData->SetSourceFiles({FAssetImportInfo::FSourceFile(Missing),FAssetImportInfo::FSourceFile(Existing)});
    Rows.Reset();
    Checks.Texture(*Texture);
    TestTrue(TEXT("An existing non-TIFF second source fails Rule 09"),Rows.ContainsByPredicate([](const FAuditRowPtr& R){
        return R->Rule==9 && R->Status==EAuditStatus::Fail;
    }));
    // Independent 1x1 grayscale TIFFs. The bilevel file uses the TIFF default of 1 bit per sample.
    const struct { const TCHAR* Label; EAuditStatus Expected; const TCHAR* Encoded; } Sources[]={
        {TEXT("1-bit TIFF fails"),EAuditStatus::Fail,TEXT("SUkqAAgAAAAIAAABBAABAAAAAQAAAAEBBAABAAAAAQAAAAMBAwABAAAAAQAAAAYBAwABAAAAAQAAABEBBAABAAAAbgAAABYBBAABAAAAAQAAABcBBAABAAAAAQAAABwBAwABAAAAAQAAAAAAAAAA")},
        {TEXT("8-bit TIFF passes"),EAuditStatus::Pass,TEXT("SUkqAAgAAAAJAAABBAABAAAAAQAAAAEBBAABAAAAAQAAAAIBAwABAAAACAAAAAMBAwABAAAAAQAAAAYBAwABAAAAAQAAABEBBAABAAAAegAAABYBBAABAAAAAQAAABcBBAABAAAAAQAAABwBAwABAAAAAQAAAAAAAAAA")},
        {TEXT("16-bit TIFF passes"),EAuditStatus::Pass,TEXT("SUkqAAgAAAAJAAABBAABAAAAAQAAAAEBBAABAAAAAQAAAAIBAwABAAAAEAAAAAMBAwABAAAAAQAAAAYBAwABAAAAAQAAABEBBAABAAAAegAAABYBBAABAAAAAQAAABcBBAABAAAAAgAAABwBAwABAAAAAQAAAAAAAAAAAA==")}
    };
    const FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir()/FGuid::NewGuid().ToString()+TEXT(".tif"));
    ON_SCOPE_EXIT { IFileManager::Get().Delete(*File); };
    for (const auto& Source : Sources)
    {
        TArray<uint8> Bytes;
        if (!TestTrue(TEXT("Write TIFF fixture"),FBase64::Decode(Source.Encoded,Bytes) && FFileHelper::SaveArrayToFile(Bytes,*File))) return false;
        Texture->AssetImportData->SetSourceFiles({FAssetImportInfo::FSourceFile(File)});
        Rows.Reset();
        Checks.Texture(*Texture);
        TestTrue(Source.Label,Rows.ContainsByPredicate([&](const FAuditRowPtr& R){
            return R->Rule==9 && R->Status==Source.Expected;
        }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanAuditRepairTest,"TitanExclusion.AssetAudit.SafeRepair",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanAuditRepairTest::RunTest(const FString&)
{
    const FString Folder=TEXT("/Game/TitanAuditTest")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Name=TEXT("T_Test_Panel_DirtMask");
    UPackage* Package=CreatePackage(*(Folder+TEXT("/Textures/")+Name));
    UTexture2D* Texture=NewObject<UTexture2D>(Package,*Name,RF_Public | RF_Standalone | RF_Transactional);
    TArray<uint8> Pixels;
    Pixels.Init(255,4*4*4);
    Texture->Source.Init(4,4,1,1,TSF_BGRA8,Pixels.GetData());
    Texture->SRGB=true;
    Texture->NeverStream=true;
    Texture->PostEditChange();
    FAssetRegistryModule::AssetCreated(Texture);
    ON_SCOPE_EXIT
    {
        GEditor->GetEditorSubsystem<UEditorAssetSubsystem>()->DeleteDirectory(Folder);
    };
    FSavePackageArgs Save;
    Save.TopLevelFlags=RF_Public | RF_Standalone;
    const FString Filename=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
    if (!TestTrue(TEXT("Save fixture"),UPackage::SavePackage(Package,Texture,*Filename,Save))) return false;
    FTitanAudit Audit;
    FText Error;
    if (!TestTrue(TEXT("Scan fixture"),Audit.Begin({}, {FAssetData(Texture)},Error))) return false;
    while (Audit.Pending()) Audit.Step();
    TestEqual(TEXT("One selected asset"),Audit.Scanned,1);
    int32 Fixes=0;
    for (const auto& R : Audit.Rows)
    {
        if (R->Fix==EAuditFix::None) continue;
        Package->SetDirtyFlag(true);
        TestFalse(TEXT("Preserve outstanding edits"),FTitanAudit::ApplyFix(*R,Error));
        Package->SetDirtyFlag(false);
        TestTrue(TEXT("Explicit safe repair"),FTitanAudit::ApplyFix(*R,Error));
        ++Fixes;
    }
    TestEqual(TEXT("Two independent fixable violations"),Fixes,2);
    TestFalse(TEXT("Linear DirtMask"),bool(Texture->SRGB));
    TestFalse(TEXT("Streaming enabled"),bool(Texture->NeverStream));
    TestTrue(TEXT("Rescan fixed fixture"),Audit.Begin({}, {FAssetData(Texture)},Error));
    while (Audit.Pending()) Audit.Step();
    TestEqual(TEXT("No remaining red lines"),Audit.Counts[2],0);
    TestFalse(TEXT("Legacy path rejected"),Audit.Begin({TEXT("/Game/Legacy")},{},Error));
    TestTrue(TEXT("Similar sibling path remains valid"),FTitanAudit::InScope(TEXT("/Game/LegacyKit")));
    // Synthetic metadata exercises right-click selection without loading a Legacy package.
    FAssetData Old(FName("/Game/Legacy/A/B"),FName("/Game/Legacy/A"),FName("B"),UTexture2D::StaticClass()->GetClassPathName());
    TestFalse(TEXT("Right-click Legacy item rejected"),Audit.Begin({}, {Old},Error));
    TestTrue(TEXT("Mixed selection skips Legacy"),Audit.Begin({TEXT("/All/Game/Legacy/A")},{Old,FAssetData(Texture)},Error));
    TestEqual(TEXT("Only official asset queued"),Audit.Total(),1);
    TestTrue(TEXT("Explicit debugging can select Legacy"),Audit.Begin({}, {Old},Error,true));
    TestEqual(TEXT("One debug asset queued"),Audit.Total(),1);
    TestFalse(TEXT("A new default scan resets debugging"),Audit.Begin({}, {Old},Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanDensityTest,"TitanExclusion.AssetAudit.TiledDensity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanDensityTest::RunTest(const FString&)
{
    UMaterialInterface* Env=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Env.M_Master_Substrate_Env"));
    if (!TestNotNull(TEXT("Env master"),Env)) return false;
    auto* Parent=NewObject<UMaterialInstanceConstant>();
    auto* Child=NewObject<UMaterialInstanceConstant>();
    Parent->SetParentEditorOnly(Env);
    auto* BC=NewObject<UTexture2D>();
    BC->Source.Init(100,100,1,1,TSF_G8);
    Parent->SetTextureParameterValueEditorOnly(FMaterialParameterInfo("Base_BC"),BC);
    Parent->SetScalarParameterValueEditorOnly(FMaterialParameterInfo("Base_UV_Tiling"),8.f);
    Child->SetParentEditorOnly(Parent);
    auto* Mesh=NewObject<UStaticMesh>();
    if (!TestTrue(TEXT("Build 100 cm density fixture"),BuildTestTriangle(*Mesh,Child,false))) return false;

    // 100 pixels over 100 cm gives 1 px/cm before the two independent multipliers.
    FAssetData Data(Mesh);
    const TPair<float,EAuditStatus> Cases[]={{0.5f,EAuditStatus::Warn},{1.f,EAuditStatus::Pass},
        {1.5f,EAuditStatus::Pass},{2.f,EAuditStatus::Pass},{2.5f,EAuditStatus::Warn}};
    for (const auto& Case : Cases)
    {
        Parent->SetScalarParameterValueEditorOnly(FMaterialParameterInfo("UV_Scale"),Case.Key);
        TArray<FAuditRowPtr> Rows;
        FTitanAssetChecks Checks{Data,Rows};
        Checks.Mesh(*Mesh);
        TestTrue(FString::Printf(TEXT("Rule 07 with inherited UV_Scale %g"),Case.Key),
            Rows.ContainsByPredicate([&](const FAuditRowPtr& R){return R->Rule==7 && R->Status==Case.Value
                && R->Message.ToString().Contains(FString::Printf(TEXT("%.2f px/cm"),8.f*Case.Key));}));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanInterfaceTest,"TitanExclusion.AssetAudit.FoliageAndHUD",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanInterfaceTest::RunTest(const FString&)
{
    UMaterialInstanceConstant* Foliage=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Foliage_Standard.MI_Preset_PBR_Foliage_Standard"));
    UMaterialInstanceConstant* HUD=LoadObject<UMaterialInstanceConstant>(nullptr,
        TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Glass_ParallaxHUD.MI_Preset_PBR_Glass_ParallaxHUD"));
    if (!TestNotNull(TEXT("Foliage preset"),Foliage) || !TestNotNull(TEXT("HUD preset"),HUD)) return false;
    for (bool Weighted : {false,true})
    {
        UStaticMesh* Mesh=NewObject<UStaticMesh>(GetTransientPackage());
        if (!TestTrue(TEXT("Build temporary triangle"),BuildTestTriangle(*Mesh,Foliage,Weighted))) return false;
        FAssetData Data(Mesh);
        TArray<FAuditRowPtr> Rows;
        FTitanAssetChecks Checks{Data,Rows};
        Checks.Mesh(*Mesh);
        TestTrue(TEXT("Foliage wind weights evaluated per section"),Rows.ContainsByPredicate([Weighted](const FAuditRowPtr& R){
            return R->Rule==22 && R->Status==(Weighted ? EAuditStatus::Pass : EAuditStatus::Fail);
        }));
    }
    auto* Instance=NewObject<UMaterialInstanceConstant>(GetTransientPackage());
    Instance->SetParentEditorOnly(HUD);
    UTexture2D* Mask=UTexture2D::CreateTransient(4,4);
    Mask->SRGB=true; Mask->NeverStream=true;
    Instance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo("Projection_Mask"),Mask);
    FAssetData Data(Instance);
    TArray<FAuditRowPtr> Rows;
    FTitanAssetChecks Checks{Data,Rows};
    Checks.Material(*Instance,false);
    TestTrue(TEXT("HUD checks effective mask, regardless of filename"),Rows.FilterByPredicate([](const FAuditRowPtr& R){
        return R->Rule==23 && R->Status==EAuditStatus::Fail;
    }).Num()>=2);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanProductionParentsTest, "TitanExclusion.AssetAudit.ProductionRule03",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanProductionParentsTest::RunTest(const FString&)
{
    // Load shipped instances so both the real asset paths and their saved parent chains are exercised.
    struct FCase { const TCHAR* Preset; const TCHAR* Master; };
    const FCase Cases[] = {
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Env_Base"), TEXT("M_Master_Substrate_Env")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Prop_Base"), TEXT("M_Master_Substrate_Prop")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Weapon_Base"), TEXT("M_Master_Substrate_Weapon")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Vehicle_Base"), TEXT("M_Master_Substrate_Vehicle")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Cloth_Cotton"), TEXT("M_Master_Substrate_Cloth")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Skin_Character"), TEXT("M_Master_Substrate_Skin")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Glass_Clear"), TEXT("M_Master_Substrate_Glass")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Decal_Standard"), TEXT("M_Master_Substrate_Decal")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Foliage_Standard"), TEXT("M_Master_Substrate_Foliage")},
        {TEXT("/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Landscape_Standard"), TEXT("M_Master_Substrate_Landscape")},
        {TEXT("/TEWaterSystem/Materials/MI_Water_TacticalLake_01"), TEXT("M_Master_SubstrateWater_01")},
        {TEXT("/TEFirstPersonView/Materials/MI_Weapon1P_Standard_01"), TEXT("M_Master_SubstrateWeapon1P_01")},
        {TEXT("/TEFirstPersonView/Materials/MI_Skin1P_Standard_01"), TEXT("M_Master_SubstrateSkin1P_01")},
        {TEXT("/TEFirstPersonView/Materials/MI_Cloth1P_Standard_01"), TEXT("M_Master_SubstrateCloth1P_01")},
        {TEXT("/TEDualRenderOptics/Materials/MI_OpticsLens_ACOG4x_01"), TEXT("M_Master_SubstrateOpticsLens_01")}
    };
    UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage());
    if (!TestTrue(TEXT("Build transient material-slot fixture"), BuildTestTriangle(*Mesh, nullptr, true))) return false;

    auto Verify = [this, Mesh](UMaterialInterface* Parent, EAuditStatus Expected)
    {
        const FString Label = Parent->GetPathName();
        auto* Instance = NewObject<UMaterialInstanceConstant>(GetTransientPackage());
        Instance->SetParentEditorOnly(Parent);
        FAssetData Data(Instance);
        TArray<FAuditRowPtr> Rows;
        FTitanAssetChecks Checks{Data, Rows};
        auto HasSingleVerdict = [&](int32 Rule)
        {
            int32 Count = 0;
            for (const FAuditRowPtr& Row : Rows)
            {
                if (Row->Rule != Rule) continue;
                if (Row->Status != Expected) return false;
                ++Count;
            }
            return Count == 1;
        };
        Checks.Material(*Instance, false);
        const bool ParentOK = TestTrue(Label + TEXT(" instance parent"), HasSingleVerdict(3));
        if (Expected == EAuditStatus::Pass)
            TestTrue(Label + TEXT(" native front node"), HasSingleVerdict(12));
        Rows.Reset();
        Mesh->GetStaticMaterials()[0].MaterialInterface = Instance;
        Checks.Mesh(*Mesh);
        const bool SlotOK = TestTrue(Label + TEXT(" mesh slot"), HasSingleVerdict(3));
        if (ParentOK && SlotOK)
            AddInfo(FString::Printf(TEXT("Rule03 [%s] parent + mesh: %s"), Expected == EAuditStatus::Pass ? TEXT("PASS") : TEXT("REJECT"), *Label));
    };
    for (const FCase& Item : Cases)
    {
        const FString Package(Item.Preset);
        const FString ObjectPath = Package + TEXT(".") + FPackageName::GetShortName(Package);
        auto* Preset = LoadObject<UMaterialInstanceConstant>(nullptr, *ObjectPath);
        if (!TestNotNull(Package, Preset)) continue;
        const UMaterial* Master = Preset->GetMaterial();
        if (!TestNotNull(Package + TEXT(" master"), Master)) continue;
        const FString Folder = Package.StartsWith(TEXT("/TEShaderLibrary/"))
            ? TEXT("/TEShaderLibrary/PBR/Masters") : FPackageName::GetLongPackagePath(Package);
        TestEqual(Package + TEXT(" canonical parent package"), Master->GetPackage()->GetName(), Folder / Item.Master);
        Verify(Preset, EAuditStatus::Pass);
    }
    auto* Other = LoadObject<UMaterial>(nullptr, TEXT("/TEWaterSystem/Materials/M_Water_Reference_01.M_Water_Reference_01"));
    if (TestNotNull(TEXT("Unlisted master in approved folder"), Other)) Verify(Other, EAuditStatus::Fail);
    UPackage* Scratch = CreatePackage(*FString::Printf(TEXT("/Temp/Rule03_%s"), *FGuid::NewGuid().ToString()));
    Scratch->SetFlags(RF_Transient);
    auto* Homonym = NewObject<UMaterial>(Scratch, TEXT("M_Master_SubstrateWater_01"), RF_Transient);
    Verify(Homonym, EAuditStatus::Fail);
    return true;
}
#endif
