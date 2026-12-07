#include "TitanAudit.h"
#include "AuditText.h"
#include "TitanAuditChecks.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Internationalization/Regex.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Blueprint.h"
#include "Materials/MaterialInstance.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ObjectRedirector.h"

namespace
{
IAssetRegistry& Registry()
{
    return FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
}
bool Under(const FString& Path, const FString& Root)
{
    return Path.Equals(Root) || Path.StartsWith(Root + TEXT("/"));
}
bool Match(const FString& Text,const TCHAR* Regex)
{
    FRegexMatcher Matcher(FRegexPattern(Regex),Text);
    return Matcher.FindNext();
}
}

int32 FTitanAudit::CategoryIndex(int32 Rule)
{
    if (Rule <= 5) return 0;
    if (Rule <= 11 || Rule == 26) return 1;
    if (Rule <= 18) return 2;
    return 3;
}
FText FTitanAudit::Category(int32 Rule)
{
    static const FText Categories[]={AuditText::DirectoryCategory(),AuditText::TextureCategory(),
        AuditText::MaterialCategory(),AuditText::RenderingCategory()};
    return Categories[CategoryIndex(Rule)];
}
FString FTitanAudit::StatusName(EAuditStatus S)
{
    if (S==EAuditStatus::Info) return TEXT("INFO");
    return S == EAuditStatus::Fail ? TEXT("FAIL") : S == EAuditStatus::Warn ? TEXT("WARN") : TEXT("PASS");
}
FText FTitanAudit::DisplayStatus(EAuditStatus Status)
{
    switch (Status)
    {
    case EAuditStatus::Fail: return AuditText::FailLabel();
    case EAuditStatus::Warn: return AuditText::WarnLabel();
    case EAuditStatus::Info: return AuditText::InfoLabel();
    default: return AuditText::PassLabel();
    }
}

bool FTitanAudit::InScope(const FString& Path,bool IncludeLegacy)
{
    return (Under(Path,TEXT("/Game")) && (IncludeLegacy || !Under(Path,TEXT("/Game/Legacy")))) || Under(Path,TEXT("/TEShaderLibrary")) || Under(Path,TEXT("/TEWeatherSystem"));
}

bool FTitanAudit::Begin(const TArray<FString>& Folders,const TArray<FAssetData>& Selected,FText& Error,bool IncludeLegacy)
{
    *this = FTitanAudit();
    IncludesLegacy=IncludeLegacy;
    auto& AR = Registry();
    AR.SearchAllAssets(true);
    TMap<FSoftObjectPath,FAssetData> Unique;
    auto Include = [&](const FAssetData& A)
    {
        if (A.IsValid() && InScope(A.PackageName.ToString(),IncludeLegacy)) Unique.Add(A.GetSoftObjectPath(),A);
    };
    for (FString Path : Folders)
    {
        Path.TrimStartAndEndInline();
        if (Path.StartsWith(TEXT("/All/"))) Path.RightChopInline(4);
        Path.RemoveFromEnd(TEXT("/"));
        if (!IncludeLegacy && Under(Path,TEXT("/Game/Legacy"))) continue;
        if (!InScope(Path,IncludeLegacy) || Path.Contains(TEXT("..")))
        {
            Error = FText::Format(AuditText::InvalidPath(),FText::AsCultureInvariant(Path));
            return false;
        }
        Scope.AddUnique(Path);
        TArray<FAssetData> Found;
        AR.GetAssetsByPath(*Path,Found,false);
        TArray<FString> Children;
        AR.GetSubPaths(Path,Children,false);
        for (const FString& Child : Children)
        {
            if (InScope(Child,IncludeLegacy)) AR.GetAssetsByPath(*Child,Found,true);
        }
        const bool DefaultGameScan=!IncludeLegacy && Path.Equals(TEXT("/Game"));
        for (const FAssetData& A : Found)
        {
            if (DefaultGameScan && A.PackageName==FName("/Game/Maps/TestMaps")) continue;
            Include(A);
        }
    }
    for (const FAssetData& A : Selected)
    {
        if (InScope(A.PackageName.ToString(),IncludeLegacy))
        {
            Scope.AddUnique(A.GetObjectPathString());
            Include(A);
            // A selected foliage MI also audits the meshes that consume it or its descendants.
            if (!A.IsInstanceOf(UMaterialInstance::StaticClass())) continue;
            const auto* MI=Cast<UMaterialInstance>(A.GetAsset());
            if (!MI || !MI->GetMaterial() || MI->GetMaterial()->GetOutermost()->GetName()!=TEXT("/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Foliage")) continue;
            TArray<FName> Queue{A.PackageName};
            TSet<FName> Visited{A.PackageName};
            for (int32 I=0;I<Queue.Num();++I)
            {
                TArray<FName> References;
                AR.GetReferencers(Queue[I],References);
                for (FName Ref : References)
                {
                    if (Visited.Contains(Ref) || !InScope(Ref.ToString(),IncludeLegacy)) continue;
                    Visited.Add(Ref);
                    TArray<FAssetData> Parents;
                    AR.GetAssetsByPackageName(Ref,Parents);
                    for (const FAssetData& Consumer : Parents)
                    {
                        if (Consumer.IsInstanceOf(UStaticMesh::StaticClass())) Include(Consumer);
                        if (Consumer.IsInstanceOf(UMaterialInstance::StaticClass())) Queue.Add(Ref);
                    }
                }
            }
        }
    }
    Unique.GenerateValueArray(Assets);
    Assets.Sort([](const FAssetData& L,const FAssetData& R){ return L.GetObjectPathString() < R.GetObjectPathString(); });
    if (Assets.IsEmpty())
    {
        Error = AuditText::EmptyScope();
        return false;
    }
    return true;
}

FString FTitanAudit::FindLegacy(FName Root)
{
    TArray<FName> Queue{Root};
    TMap<FName,FName> Parent;
    Parent.Add(Root,NAME_None);
    for (int32 I=0; I<Queue.Num(); ++I)
    {
        const FName Current = Queue[I];
        if (!DependencyCache.Contains(Current))
        {
            TArray<FName> Edges;
            Registry().GetDependencies(Current,Edges,UE::AssetRegistry::EDependencyCategory::Package);
            DependencyCache.Add(Current,MoveTemp(Edges));
        }
        for (const FName Dep : DependencyCache.FindChecked(Current))
        {
            if (Parent.Contains(Dep) || Dep.ToString().StartsWith(TEXT("/Script/"))) continue;
            Parent.Add(Dep,Current);
            if (Under(Dep.ToString(),TEXT("/Game/Legacy")))
            {
                FString Chain = Dep.ToString();
                for (FName P=Current; !P.IsNone(); P=Parent.FindChecked(P)) Chain=P.ToString()+TEXT(" → ")+Chain;
                return Chain;
            }
            Queue.Add(Dep);
        }
    }
    return {};
}

void FTitanAssetChecks::Add(int32 Rule, EAuditStatus Status, FText Message, EAuditFix Fix, FSoftObjectPath Target)
{
    if (Status!=EAuditStatus::Info) Worst=FMath::Max(Worst,Status);
    Rows.Add(MakeShared<FAuditRow>(FAuditRow{Asset,Rule,Status,MoveTemp(Message),Fix,MoveTemp(Target)}));
}
void FTitanAssetChecks::Check(int32 Rule,bool Good,const FText& Pass,const FText& Fail)
{
    Add(Rule,Good ? EAuditStatus::Pass : EAuditStatus::Fail,Good ? Pass : Fail);
}

void FTitanAudit::Step()
{
    if (!Pending()) return;
    const FAssetData& A = Assets[Scanned];
    FTitanAssetChecks C{A,Rows};
    const FString Name = A.AssetName.ToString(), Folder=A.PackagePath.ToString();
    const FString Class = A.AssetClassPath.GetAssetName().ToString();
    const bool Library=Under(Folder,TEXT("/TEShaderLibrary"));
    const bool Weather=Under(Folder,TEXT("/TEWeatherSystem"));
    const bool PBR=Under(Folder,TEXT("/TEShaderLibrary/PBR"));
    const bool IsTexture=A.IsInstanceOf(UTexture2D::StaticClass());
    const bool IsMI=A.IsInstanceOf(UMaterialInstance::StaticClass());
    const bool IsStatic=Class==TEXT("StaticMesh"), IsSkel=Class==TEXT("SkeletalMesh");
    if (!Library)
    {
        const FString Segments=Folder+TEXT("/");
        TArray<FString> NameParts;
        Name.ParseIntoArray(NameParts,TEXT("_"),false);
        const bool MeshRoot=!Segments.Contains(TEXT("/Materials/")) && !Segments.Contains(TEXT("/Textures/"))
            && (NameParts.Num()!=4 || Folder.EndsWith(TEXT("/")+NameParts[1]));
        const bool Layout=!Segments.Contains(TEXT("/Meshes/")) && (!(IsStatic || IsSkel) || MeshRoot || (Weather && Folder==TEXT("/TEWeatherSystem/Geometry")))
            && (!IsMI || Folder.EndsWith(TEXT("/Materials"))) && (!IsTexture || Folder.EndsWith(TEXT("/Textures")));
        C.Check(1,Layout,AuditText::ValidFolder(),AuditText::FixFolder());
        FString Prefix = IsStatic ? TEXT("SM") : IsSkel ? TEXT("SK") : IsMI ? TEXT("MI") : IsTexture ? TEXT("T") :
            Class==TEXT("Material") ? TEXT("M") : Class==TEXT("MaterialFunction") ? TEXT("MF") :
            Weather && Class==TEXT("TEWeatherPresetDataAsset") ? TEXT("DA") :
            Weather && Class==TEXT("World") ? TEXT("L") : Weather && Class==TEXT("NiagaraSystem") ? TEXT("NS") :
            Class==TEXT("SubsurfaceProfile") ? TEXT("SSP") : Class==TEXT("MaterialParameterCollection") ? TEXT("MPC") : TEXT("");
        if (!Prefix.IsEmpty())
        {
            const TCHAR* Word=TEXT("^[A-Z][A-Za-z0-9]*$");
            const TCHAR* Number=TEXT("^[0-9]{2}$");
            const bool FourFields=NameParts.Num()==4 && (Match(NameParts[2],Word) || Match(NameParts[2],Number));
            // A texture may inherit a numbered part from its mesh, e.g. Wall_02 or Pack_01.
            const bool NumberedPart=IsTexture && NameParts.Num()==5 && Match(NameParts[2],Word) && Match(NameParts[3],Number);
            const bool ValidStem=(FourFields || NumberedPart) && NameParts[0].Equals(Prefix,ESearchCase::CaseSensitive)
                && Match(NameParts[1],Word) && !Match(Name,TEXT("(Wpn|Env|WPN|ENV)(?=[A-Z0-9_]|$)"));
            const FString& Descriptor=NameParts.Last();
            if (ValidStem && IsTexture && Descriptor.Equals(TEXT("H"),ESearchCase::CaseSensitive))
            {
                C.Add(2,EAuditStatus::Warn,AuditText::UnusedHeight());
            }
            else
            {
                const bool ValidDescriptor=IsTexture
                    ? Match(Descriptor,TEXT("^(BC|ORM|N|DetailNormal|DirtMask|FeatureMask|Emissive|Mask)$"))
                    : ((IsStatic || IsSkel || IsMI) ? Match(Descriptor,Number) : (Match(Descriptor,Word) || Match(Descriptor,Number)));
                C.Check(2,ValidStem && ValidDescriptor,AuditText::ValidName(),
                    AuditText::FixName());
            }
        }
    }
    if (Library || Weather || Class==TEXT("ObjectRedirector"))
    {
        TArray<FName> Edges;
        Registry().GetDependencies(A.PackageName,Edges,UE::AssetRegistry::EDependencyCategory::Package | UE::AssetRegistry::EDependencyCategory::Manage);
        TArray<FString> Foreign;
        for (FName Dep : Edges)
        {
            const FString P=Dep.ToString();
            if (Weather && !Under(P,TEXT("/TEWeatherSystem")) && !Under(P,TEXT("/Engine")) && !Under(P,TEXT("/Niagara"))
                && !Under(P,TEXT("/Script")) && P!=TEXT("/TEShaderLibrary/_Core/MPC_Weather")
                && !((Class==TEXT("World") || IsMI) && Under(P,TEXT("/TEShaderLibrary/PBR/Presets"))))
                Foreign.Add(P);
            if (Library && !Under(P,TEXT("/TEShaderLibrary")) && !Under(P,TEXT("/Script"))) Foreign.Add(P);
        }
        if (Class==TEXT("ObjectRedirector")) C.Add(4,EAuditStatus::Fail,AuditText::Redirector());
        else if ((Library || Weather) && A.IsInstanceOf(UBlueprint::StaticClass())) C.Add(4,EAuditStatus::Fail,AuditText::LibraryBlueprint());
        else if (!Foreign.IsEmpty()) C.Add(4,EAuditStatus::Fail,FText::Format(AuditText::ExternalDependencies(),FText::AsCultureInvariant(FString::Join(Foreign,TEXT(", ")))));
        else C.Add(4,EAuditStatus::Pass,AuditText::ValidDependencies());
    }
    const bool Legacy=Under(Folder,TEXT("/Game/Legacy"));
    const FString Chain=Legacy ? FString() : FindLegacy(A.PackageName);
    if (!Legacy) C.Check(5,Chain.IsEmpty(),AuditText::NoLegacy(),FText::Format(AuditText::LegacyChain(),FText::AsCultureInvariant(Chain)));
    auto Missing=[&](){C.Add(3,EAuditStatus::Fail,AuditText::LoadFailed());};
    if (!Library && IsTexture)
    {
        if (auto* T=Cast<UTexture2D>(A.GetAsset())) C.Texture(*T); else Missing();
    }
    if (Weather && Class==TEXT("Material"))
    {
        if (auto* M=Cast<UMaterial>(A.GetAsset()))
        {
            const bool Lens=Name==TEXT("M_PostProcess_WeatherLens_01") && M->MaterialDomain==MD_PostProcess;
            const bool Sprite=(Name==TEXT("M_Weather_Rain_01") || Name==TEXT("M_Weather_Dust_01")) && M->MaterialDomain==MD_Surface && M->GetUsageByFlag(MATUSAGE_NiagaraSprites);
            C.Check(12,Lens || Sprite,AuditText::WeatherDomain(),AuditText::FixWeatherDomain());
        }
        else Missing();
    }
    else if ((!Library || PBR) && (IsMI || Class==TEXT("Material")))
    {
        if (auto* M=Cast<UMaterialInterface>(A.GetAsset())) C.Material(*M,Library); else Missing();
    }
    if ((PBR || !Library) && (Class==TEXT("MaterialFunction") || Class==TEXT("Material")))
    {
        if (UObject* Object=A.GetAsset()) C.Graph(*Object); else Missing();
    }
    if (!Library && IsStatic)
    {
        if (auto* M=Cast<UStaticMesh>(A.GetAsset())) C.Mesh(*M); else Missing();
    }
    if (!Library && IsSkel) C.Add(8,EAuditStatus::Warn,AuditText::SkeletalDensity());
    if (A.PackageName==FName("/TEShaderLibrary/Lookdev/Maps/L_Lookdev_Master") || (!Library && Class==TEXT("World")))
    {
        C.Add(19,EAuditStatus::Info,AuditText::LookdevCamera());
        C.Add(20,EAuditStatus::Info,AuditText::LookdevState());
        C.Add(25,EAuditStatus::Info,AuditText::RenderBudget());
    }
    const int32 Bucket=static_cast<int32>(C.Worst);
    ++Counts[Bucket];
    ++(Library ? LibraryCounts : Legacy ? LegacyCounts : Business)[Bucket];
    ++Scanned;
}

