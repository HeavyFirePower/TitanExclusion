#include "TitanAudit.h"
#include "AuditText.h"
#include "HAL/PlatformMutex.h"
#include "Misc/ScopeExit.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "UObject/SavePackage.h"

bool FTitanAudit::ApplyFix(const FAuditRow& R,FText& Error)
{
    UTexture2D* T=Cast<UTexture2D>(R.FixTarget.TryLoad());
    if (!T || R.Fix==EAuditFix::None) { Error=AuditText::InvalidFix(); return false; }
    UPackage* Package=T->GetOutermost();
    const FString PackageName=Package->GetName();
    const FString File=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
    if (!PackageName.StartsWith(TEXT("/Game/")) || !InScope(PackageName) || Package->IsDirty() ||
        !IFileManager::Get().FileExists(*File) || IFileManager::Get().IsReadOnly(*File))
    {
        Error=FText::Format(AuditText::ReadOnlyFix(),FText::AsCultureInvariant(PackageName)); return false;
    }
    bool HUD=false;
    if (R.Rule==23)
    {
        UMaterialInterface* MI=Cast<UMaterialInterface>(R.Asset.GetAsset());
        UTexture* Current=nullptr;
        FGuid Id;
        bool Active=false;
        HUD=MI && MI->GetStaticSwitchParameterValue(FMaterialParameterInfo("bUse_Parallax_Projection"),Active,Id) && Active
            && MI->GetTextureParameterValue(FMaterialParameterInfo("Projection_Mask"),Current) && Current==T;
    }
    const FString Name=T->GetName();
    const bool NamedMask=Name.EndsWith(TEXT("_ORM")) || Name.EndsWith(TEXT("_DirtMask")) || Name.EndsWith(TEXT("_FeatureMask"));
    bool Legal=(R.Fix==EAuditFix::EnableSRGB && Name.EndsWith(TEXT("_BC"))) ||
        (R.Fix==EAuditFix::DisableSRGB && (NamedMask || HUD)) ||
        (R.Fix==EAuditFix::AllowStreaming && (Name.EndsWith(TEXT("_DirtMask")) || HUD));
    if (!Legal || (R.Rule==23 && !HUD)) { Error=AuditText::RescanFix(); return false; }
    const bool OldSRGB=T->SRGB, OldNever=T->NeverStream;
    const bool NewSRGB=R.Fix==EAuditFix::AllowStreaming ? OldSRGB : R.Fix==EAuditFix::EnableSRGB;
    const bool NewNever=R.Fix==EAuditFix::AllowStreaming ? false : OldNever;
    if (NewSRGB==OldSRGB && NewNever==OldNever) return true;
    FScopedTransaction Tx(AuditText::RepairTransaction());
    T->Modify();
    T->PreEditChange(nullptr);
    T->SRGB=NewSRGB; T->NeverStream=NewNever;
    T->PostEditChange();
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public | RF_Standalone;
    if (T->SRGB==NewSRGB && T->NeverStream==NewNever && UPackage::SavePackage(Package,T,*File,Args)) return true;
    T->SRGB=OldSRGB; T->NeverStream=OldNever; T->PostEditChange();
    Package->SetDirtyFlag(false); Tx.Cancel();
    Error=FText::Format(AuditText::SaveFailed(),FText::AsCultureInvariant(File));
    return false;
}

bool FTitanAudit::Export(FText& Destination) const
{
    if (Pending() || !Scanned) { Destination=AuditText::ExportNotReady(); return false; }
    const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Reports/AssetAudit"));
    IFileManager::Get().MakeDirectory(*Dir,true);
    auto Root=MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    Root->SetStringField(TEXT("scope"),FString::Join(Scope,TEXT(", ")));
    const int32 BusinessTotal=Business[0]+Business[1]+Business[2];
    Root->SetNumberField(TEXT("scanned"),BusinessTotal);
    Root->SetNumberField(TEXT("inspected"),Scanned);
    Root->SetBoolField(TEXT("includeLegacy"),IncludesLegacy);
    auto Lib=MakeShared<FJsonObject>(), Legacy=MakeShared<FJsonObject>();
    for (int32 I=0; I<3; ++I)
    {
        const FString Status=StatusName(static_cast<EAuditStatus>(I));
        Root->SetNumberField(Status,Business[I]);
        Lib->SetNumberField(Status,LibraryCounts[I]);
        Legacy->SetNumberField(Status,LegacyCounts[I]);
    }
    Root->SetObjectField(TEXT("readOnlyLibrary"),Lib);
    Root->SetObjectField(TEXT("legacyDebug"),Legacy);
    FString Markdown=FText::Format(AuditText::ReportHeader(),
        FText::AsCultureInvariant(FString::Join(Scope,TEXT(", "))),IncludesLegacy ? AuditText::Enabled() : AuditText::Disabled(),BusinessTotal,Business[0],Business[2],Business[1],Scanned,LibraryCounts[2],LegacyCounts[2]).ToString();
    TArray<TSharedPtr<FJsonValue>> JsonRows;
    for (const auto& R : Rows)
    {
        auto Object=MakeShared<FJsonObject>();
        const FString Status=StatusName(R->Status), Group=Category(R->Rule).ToString(), Path=R->Asset.GetObjectPathString();
        Object->SetStringField(TEXT("status"),Status);
        Object->SetNumberField(TEXT("rule"),R->Rule);
        Object->SetStringField(TEXT("category"),Group);
        Object->SetStringField(TEXT("asset"),R->Asset.AssetName.ToString());
        Object->SetStringField(TEXT("path"),Path);
        Object->SetStringField(TEXT("population"),Path.StartsWith(TEXT("/TEShaderLibrary/")) ? TEXT("library") :
            InScope(R->Asset.PackageName.ToString()) ? TEXT("business") : TEXT("legacy-debug"));
        const FString Message=R->Message.ToString();
        Object->SetStringField(TEXT("message"),Message);
        Object->SetBoolField(TEXT("fixable"),R->Fix!=EAuditFix::None);
        if (R->Fix!=EAuditFix::None) Object->SetStringField(TEXT("fixTarget"),R->FixTarget.ToString());
        JsonRows.Add(MakeShared<FJsonValueObject>(Object));
        const FText Rule=FText::Format(AuditText::RuleNumber(),FText::AsCultureInvariant(FString::Printf(TEXT("%02d"),R->Rule)));
        Markdown+=FString::Printf(TEXT("|%s|%s|%s|%s|%s|%s|\n"),*Status,*Rule.ToString(),*Group,
            *R->Asset.AssetName.ToString(),*Path,*Message.Replace(TEXT("|"),TEXT("\\|")));
    }
    Root->SetArrayField(TEXT("rows"),JsonRows);
    FString Json;
    auto Writer=TJsonWriterFactory<>::Create(&Json);
    UE::FPlatformSystemWideMutex Lock(TEXT("TitanAssetAuditReportWriter"),FTimespan::FromSeconds(2));
    if (!Lock.IsValid()) { Destination=AuditText::ReportBusy(); return false; }
    auto& Files=IFileManager::Get();
    const FString MD=Dir/TEXT("AuditReport.md"), JS=Dir/TEXT("AuditReport.json");
    const FString TempMD=MD+TEXT(".tmp"), TempJS=JS+TEXT(".tmp"), Backup=MD+TEXT(".bak");
    ON_SCOPE_EXIT
    {
        Files.Delete(*TempMD); Files.Delete(*TempJS);
    };
    Destination=FText::Format(AuditText::ReportWriteFailed(),FText::AsCultureInvariant(Dir));
    if (!FJsonSerializer::Serialize(Root,Writer) ||
        !FFileHelper::SaveStringToFile(Markdown,*TempMD,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
        !FFileHelper::SaveStringToFile(Json,*TempJS,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    const bool HadMD=Files.FileExists(*MD);
    if (HadMD && Files.Copy(*Backup,*MD)!=COPY_OK) return false;
    if (!Files.Move(*MD,*TempMD)) return false;
    if (!Files.Move(*JS,*TempJS))
    {
        if (HadMD) Files.Move(*MD,*Backup); else Files.Delete(*MD);
        return false;
    }
    Files.Delete(*Backup);
    Destination=FText::AsCultureInvariant(Dir);
    return true;
}
