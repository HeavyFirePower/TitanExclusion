#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "Containers/Ticker.h"
#include "Editor.h"
#include "EditorLevelUtils.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "LevelUtils.h"
#include "Misc/PackageName.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/Package.h"

namespace
{
UWorld* GetLookdevWorld()
{
    static const FName MasterPackage(TEXT("/TEShaderLibrary/Lookdev/Maps/L_Lookdev_Master"));
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    return IsValid(World) && World->WorldType == EWorldType::Editor &&
        World->GetPackage()->GetFName() == MasterPackage ? World : nullptr;
}

bool IsLightingSublevel(const ULevelStreaming* Streaming)
{
    return IsValid(Streaming) && FPackageName::GetShortName(Streaming->GetWorldAssetPackageFName())
        .StartsWith(TEXT("L_Lookdev_Lighting_"));
}
}

class FTEShaderLibraryEditorModule final : public IModuleInterface
{
public:
    void StartupModule() override
    {
        FEditorDelegates::RefreshLevelBrowser.AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        FEditorDelegates::PostUndoRedo.AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        FEditorDelegates::OnMapOpened.AddRaw(this, &FTEShaderLibraryEditorModule::OnMapOpened);
        GEditor->OnLevelActorListChanged().AddRaw(this, &FTEShaderLibraryEditorModule::QueueVisibilityCheck);
        QueueVisibilityCheck();
    }

    void ShutdownModule() override
    {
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
    void OnMapOpened(const FString&, bool)
    {
        SelectedLighting.Reset();
        QueueVisibilityCheck();
    }

    void QueueVisibilityCheck()
    {
        if (!bIsHandlingVisibility && !PendingCheck.IsValid() && GetLookdevWorld())
        {
            // Finish the Levels panel's visibility transaction before updating its siblings.
            PendingCheck = FTSTicker::GetCoreTicker().AddTicker(
                FTickerDelegate::CreateRaw(this, &FTEShaderLibraryEditorModule::CheckVisibility));
        }
    }

    bool CheckVisibility(float)
    {
        PendingCheck.Reset();
        UWorld* World = GetLookdevWorld();
        if (!World || !World->PersistentLevel)
        {
            return false;
        }

        TGuardValue<bool> Guard(bIsHandlingVisibility, true);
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

    TWeakObjectPtr<ULevelStreaming> SelectedLighting;
    FTSTicker::FDelegateHandle PendingCheck;
    bool bIsHandlingVisibility = false;
};

IMPLEMENT_MODULE(FTEShaderLibraryEditorModule, TEShaderLibraryEditor)
#endif
