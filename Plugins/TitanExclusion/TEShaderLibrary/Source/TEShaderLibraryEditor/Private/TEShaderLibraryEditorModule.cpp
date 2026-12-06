#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "Containers/Ticker.h"
#include "Editor.h"
#include "Engine/LevelStreamingDynamic.h"
#include "FileHelpers.h"
#include "Framework/Commands/UIAction.h"
#include "ToolMenus.h"
#include "EditorLevelUtils.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "LevelUtils.h"
#include "LevelEditorViewport.h"
#include "SEditorViewport.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/Package.h"

namespace
{
const FString Studio(TEXT("/TEShaderLibrary/Showcase/Maps/L_Showcase_Studio"));
const FString SetsRoot(TEXT("/TEShaderLibrary/Showcase/Maps/Sublevels/L_Showcase_Sub_"));
const TCHAR* const SetNames[] = { TEXT("TacticalDark"), TEXT("DesertDaylight"), TEXT("CleanStudio") };

UWorld* GetManagedWorld()
{
    static const FName MasterPackage(TEXT("/TEShaderLibrary/Lookdev/Maps/L_Lookdev_Master"));
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    return IsValid(World) && World->WorldType == EWorldType::Editor &&
        (World->GetPackage()->GetFName() == MasterPackage || World->GetPackage()->GetName() == Studio) ? World : nullptr;
}

bool IsLightingSublevel(const ULevelStreaming* Streaming)
{
    if (!IsValid(Streaming)) return false;
    if (Streaming->GetWorldAssetPackageName().StartsWith(SetsRoot)) return true;
    return FPackageName::GetShortName(Streaming->GetWorldAssetPackageFName())
        .StartsWith(TEXT("L_Lookdev_Lighting_"));
}
}

class FTEShaderLibraryEditorModule final : public IModuleInterface
{
public:
    void StartupModule() override
    {
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FTEShaderLibraryEditorModule::RegisterShowcaseMenu));
        FEditorDelegates::RefreshLevelBrowser.AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        FEditorDelegates::PostUndoRedo.AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        FEditorDelegates::OnMapOpened.AddRaw(this, &FTEShaderLibraryEditorModule::OnMapOpened);
        GEditor->OnLevelActorListChanged().AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        QueueVisibilityCheck();
    }

    void ShutdownModule() override
    {
        RestoreShowcaseViewport();
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        FEditorDelegates::RefreshLevelBrowser.RemoveAll(this);
        FEditorDelegates::PostUndoRedo.RemoveAll(this);
        FEditorDelegates::OnMapOpened.RemoveAll(this);
        if (GEditor)
        {
            GEditor->OnLevelActorListChanged().RemoveAll(this);
        }
        FTSTicker::GetCoreTicker().RemoveTicker(PendingCheck);
    }

private:
    static UWorld* ShowcaseWorld()
    {
        UWorld* World = GetManagedWorld();
        return World && World->GetPackage()->GetName() == Studio && !GEditor->PlayWorld ? World : nullptr;
    }

    static void OpenStudio()
    {
        if (ShowcaseWorld() || !FEditorFileUtils::SaveDirtyPackages(true, true, true)) return;
        FEditorFileUtils::LoadMap(FPackageName::LongPackageNameToFilename(Studio, FPackageName::GetMapPackageExtension()));
    }

    void SelectSet(FString Path)
    {
        UWorld* World = ShowcaseWorld();
        if (!World) return;
        for (ULevelStreaming* Level : World->GetStreamingLevels())
        {
            if (Level && Level->GetWorldAssetPackageName() == Path)
            {
                SelectedLighting.Reset();
                for (ULevelStreaming* Other : World->GetStreamingLevels())
                    if (Other && Other != Level && Other->GetShouldBeVisibleInEditor())
                        if (ULevel* Loaded = Other->GetLoadedLevel()) UEditorLevelUtils::SetLevelVisibility(Loaded, false, false);
                if (ULevel* Loaded = Level->GetLoadedLevel())
                    UEditorLevelUtils::SetLevelVisibility(Loaded, true, false);
                else
                    Level->SetShouldBeVisibleInEditor(true);
                QueueVisibilityCheck();
                return;
            }
        }
    }

    void RegisterShowcaseMenu()
    {
        FToolMenuOwnerScoped Owner(this);
        auto& Section = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools")->FindOrAddSection("TitanExclusionShaderLibrary");
        Section.AddSubMenu("TEShaderLibraryEditor", FText::FromString(TEXT("TEShaderLibraryEditor")), FText::GetEmpty(),
            FNewToolMenuDelegate::CreateLambda([this](UToolMenu* Menu)
            {
                auto& Actions = Menu->AddSection("Showcase", FText::FromString(TEXT("Showcase")));
                Actions.AddMenuEntry("OpenStudio", FText::FromString(TEXT("Open Showcase Studio")), FText::GetEmpty(),
                    FSlateIcon(), FUIAction(FExecuteAction::CreateStatic(&OpenStudio),
                    FCanExecuteAction::CreateLambda([] { return GEditor && !GEditor->PlayWorld; })));
                for (const TCHAR* Name : SetNames)
                {
                    const FString Path = SetsRoot + Name;
                    Actions.AddMenuEntry(FName(Name), FText::FromString(FName::NameToDisplayString(Name, false)), FText::GetEmpty(),
                        FSlateIcon(), FUIAction(FExecuteAction::CreateRaw(this, &FTEShaderLibraryEditorModule::SelectSet, Path),
                        FCanExecuteAction::CreateLambda([] { return ShowcaseWorld() != nullptr; }),
                        FIsActionChecked::CreateLambda([Path]
                        {
                            if (UWorld* World = ShowcaseWorld())
                                for (ULevelStreaming* Level : World->GetStreamingLevels())
                                    if (Level && Level->GetWorldAssetPackageName() == Path)
                                        return Level->GetShouldBeVisibleInEditor();
                            return false;
                        })), EUserInterfaceActionType::RadioButton);
                }
            }));
    }

    void OnMapOpened(const FString&, bool)
    {
        RestoreShowcaseViewport();
        SelectedLighting.Reset();
        QueueVisibilityCheck();
    }

    void RestoreShowcaseViewport()
    {
        if (TSharedPtr<FEditorViewportClient> Client = PreviewViewport.Pin())
        {
            Client->SetGameView(bPreviousGameView);
            Client->ExposureSettings = PreviousExposure;
            Client->ViewFOV = PreviousFOV;
            Client->Invalidate();
        }
        PreviewViewport.Reset();
    }

    void FrameShowcase(UWorld* World)
    {
        if (PreviewViewport.IsValid() || World->GetPackage()->GetName() != Studio) return;
        for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
        {
            if (!Client || !Client->IsPerspective() || Client->GetWorld() != World) continue;
            const TSharedPtr<SEditorViewport> Widget = Client->GetEditorViewportWidget();
            if (!Widget || !Widget->GetViewportClient()) continue;
            PreviewViewport = Widget->GetViewportClient();
            PreviousExposure = Client->ExposureSettings;
            PreviousFOV = Client->ViewFOV;
            bPreviousGameView = Client->IsInGameView();
            Client->SetGameView(true);
            Client->ExposureSettings.bFixed = false;
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (It->GetActorLabel() != TEXT("Cam_Hero_ThreeQuarter")) continue;
                if (UCameraComponent* Camera = It->FindComponentByClass<UCameraComponent>())
                {
                    FMinimalViewInfo View;
                    Camera->GetCameraView(0.f, View);
                    Client->SetViewLocation(View.Location);
                    Client->SetViewRotation(View.Rotation);
                    Client->ViewFOV = View.FOV;
                }
                break;
            }
            Client->Invalidate();
            break;
        }
    }

    void QueueVisibilityCheck()
    {
        if (!bIsHandlingVisibility && !PendingCheck.IsValid() && GetManagedWorld())
        {
            // Finish the Levels panel's visibility transaction before updating its siblings.
            PendingCheck = FTSTicker::GetCoreTicker().AddTicker(
                FTickerDelegate::CreateRaw(this, &FTEShaderLibraryEditorModule::CheckVisibility));
        }
    }

    bool CheckVisibility(float)
    {
        PendingCheck.Reset();
        UWorld* World = GetManagedWorld();
        if (!World || !World->PersistentLevel)
        {
            return false;
        }

        TGuardValue<bool> Guard(bIsHandlingVisibility, true);
        FrameShowcase(World);
        TArray<ULevelStreaming*, TInlineAllocator<3>> Lighting;
        ULevelStreaming* Winner = nullptr;
        for (ULevelStreaming* Streaming : World->GetStreamingLevels())
        {
            if (IsLightingSublevel(Streaming))
            {
                Lighting.Add(Streaming);
                if (Streaming->GetShouldBeVisibleInEditor() && (!Winner || Winner == SelectedLighting.Get()))
                {
                    Winner = Streaming;
                }
            }
        }

        // Clicking the only active eye again keeps that scenario selected.
        if (!Winner && !Lighting.IsEmpty())
        {
            Winner = Lighting.Contains(SelectedLighting.Get()) ? SelectedLighting.Get() : Lighting[0];
        }
        SelectedLighting = Winner;

        bool bChanged = false;
        if (!FLevelUtils::IsLevelVisible(World->PersistentLevel))
        {
            UEditorLevelUtils::SetLevelVisibility(World->PersistentLevel, true, false);
            bChanged = true;
        }
        for (ULevelStreaming* Streaming : Lighting)
        {
            const bool bShow = Streaming == Winner;
            if (World->GetPackage()->GetName() == Studio)
            {
                if (auto* Dynamic = Cast<ULevelStreamingDynamic>(Streaming))
                {
                    if (Dynamic->bInitiallyLoaded != bShow || Dynamic->bInitiallyVisible != bShow)
                    {
                        Dynamic->Modify();
                        Dynamic->bInitiallyLoaded = bShow;
                        Dynamic->bInitiallyVisible = bShow;
                        World->MarkPackageDirty();
                    }
                }
            }
            if (Streaming->GetShouldBeVisibleInEditor() != bShow)
            {
                if (ULevel* Level = Streaming->GetLoadedLevel())
                {
                    UEditorLevelUtils::SetLevelVisibility(Level, bShow, false);
                }
                else
                {
                    Streaming->SetShouldBeVisibleInEditor(bShow);
                }
                bChanged = true;
            }
        }
        if (bChanged)
        {
            FEditorDelegates::RefreshLevelBrowser.Broadcast();
        }
        return false;
    }

    TWeakPtr<FEditorViewportClient> PreviewViewport;
    FExposureSettings PreviousExposure;
    float PreviousFOV = 90.f;
    bool bPreviousGameView = false;
    TWeakObjectPtr<ULevelStreaming> SelectedLighting;
    FTSTicker::FDelegateHandle PendingCheck;
    bool bIsHandlingVisibility = false;
};

IMPLEMENT_MODULE(FTEShaderLibraryEditorModule, TEShaderLibraryEditor)
#endif
