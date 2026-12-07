#include "TitanAuditChecks.h"
#include "AuditText.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialParameters.h"
#include "Engine/Texture2D.h"
#include "EditorFramework/AssetImportData.h"
#if WITH_LIBTIFF
THIRD_PARTY_INCLUDES_START
#include <tiffio.h>
THIRD_PARTY_INCLUDES_END
#endif

namespace
{
uint16 ReadTiffBitsPerSample(const FString& Filename)
{
    // Decoders can expand sub-byte samples to 8 bits. Inspect the source directory tag directly.
    uint16 Bits=0;
#if WITH_LIBTIFF
#if PLATFORM_WINDOWS
    TIFF* File=TIFFOpenW(*Filename,"r");
#else
    TIFF* File=TIFFOpen(TCHAR_TO_UTF8(*Filename),"r");
#endif
    if (File)
    {
        if (!TIFFGetFieldDefaulted(File,TIFFTAG_BITSPERSAMPLE,&Bits)) Bits=0;
        TIFFClose(File);
    }
#endif
    return Bits;
}

void TextureFlag(FTitanAssetChecks& C,UTexture& T,int32 Rule,bool Good,EAuditFix Fix,const FText& Hint)
{
    if (Good) return;
    const FSoftObjectPath Target(&T);
    const bool Editable=T.GetOutermost()->GetName().StartsWith(TEXT("/Game/"))
        && FTitanAudit::InScope(T.GetOutermost()->GetName());
    C.Add(Rule,EAuditStatus::Fail,FText::Format(AuditText::TextureFinding(),FText::AsCultureInvariant(T.GetPathName()),Hint),Editable ? Fix : EAuditFix::None,Target);
}
}

FString FTitanAssetChecks::ApprovedMasterKind(const UMaterial* Master)
{
    if (!Master) return {};
    static const TMap<FString, FString> ByObjectPath = []
    {
        TMap<FString, FString> Masters;
        auto Register = [&Masters](const TCHAR* Folder, const FString& Name, const TCHAR* Kind)
        {
            Masters.Add(FString::Printf(TEXT("%s/%s.%s"), Folder, *Name, *Name), Kind);
        };
        for (const TCHAR* Kind : {TEXT("Env"), TEXT("Prop"), TEXT("Weapon"), TEXT("Vehicle"),
             TEXT("Cloth"), TEXT("Skin"), TEXT("Glass"), TEXT("Decal"), TEXT("Foliage"), TEXT("Landscape")})
        {
            Register(TEXT("/TEShaderLibrary/PBR/Masters"), FString(TEXT("M_Master_Substrate_")) + Kind, Kind);
        }
        Register(TEXT("/TEWaterSystem/Materials"), TEXT("M_Master_SubstrateWater_01"), TEXT("Water"));
        Register(TEXT("/TEFirstPersonView/Materials"), TEXT("M_Master_SubstrateWeapon1P_01"), TEXT("Weapon"));
        Register(TEXT("/TEFirstPersonView/Materials"), TEXT("M_Master_SubstrateSkin1P_01"), TEXT("Skin"));
        Register(TEXT("/TEFirstPersonView/Materials"), TEXT("M_Master_SubstrateCloth1P_01"), TEXT("Cloth"));
        Register(TEXT("/TEDualRenderOptics/Materials"), TEXT("M_Master_SubstrateOpticsLens_01"), TEXT("OpticsLens"));
        return Masters;
    }();
    return ByObjectPath.FindRef(Master->GetPathName());
}

void FTitanAssetChecks::Texture(UTexture2D& T)
{
    const FString N=T.GetName();
    const bool NormalMap=N.EndsWith(TEXT("_N")) || N.EndsWith(TEXT("_DetailNormal"));
    const bool Production=NormalMap || N.EndsWith(TEXT("_BC")) || N.EndsWith(TEXT("_ORM")) ||
        N.EndsWith(TEXT("_Emissive")) || N.EndsWith(TEXT("_FeatureMask")) || N.EndsWith(TEXT("_DirtMask"));
    if (Production && T.AssetImportData)
    {
        for (const FString& Src : T.AssetImportData->ExtractFilenames())
        {
            if (Src.IsEmpty() || !FPaths::FileExists(Src)) continue;
            const FString Ext=FPaths::GetExtension(Src).ToLower();
            if (Ext!=TEXT("tif") && Ext!=TEXT("tiff"))
            {
                Add(9,EAuditStatus::Fail,FText::Format(AuditText::SourceFormat(),FText::AsCultureInvariant(Src)));
                continue;
            }
            const uint16 Depth=ReadTiffBitsPerSample(Src);
            if (!Depth)
            {
                Add(9,EAuditStatus::Warn,FText::Format(AuditText::UnreadableDepth(),FText::AsCultureInvariant(Src)));
                continue;
            }
            const FText Source=FText::AsCultureInvariant(Src);
            Check(9,Depth>=8,FText::Format(AuditText::SourceDepth(),int32(Depth),NormalMap ? AuditText::NormalDepthAdvice() : FText::GetEmpty(),Source),
                FText::Format(AuditText::LowDepth(),int32(Depth),Source));
        }
    }
    if (N.EndsWith(TEXT("_BC")))
    {
        if (!N.StartsWith(TEXT("T_Default_")) && !(Asset.PackagePath.ToString()+TEXT("/")).Contains(TEXT("/_Core/"))) Albedo(T);
        if (T.SRGB) Add(10,EAuditStatus::Pass,AuditText::BaseColorGamma());
        else TextureFlag(*this,T,10,false,EAuditFix::EnableSRGB,AuditText::EnableGamma());
    }
    if (N.EndsWith(TEXT("_ORM")) || N.EndsWith(TEXT("_DirtMask")) || N.EndsWith(TEXT("_FeatureMask")))
    {
        TextureFlag(*this,T,10,!T.SRGB,EAuditFix::DisableSRGB,AuditText::DisableGamma());
        if (N.EndsWith(TEXT("_DirtMask")))
            TextureFlag(*this,T,10,!T.NeverStream,EAuditFix::AllowStreaming,AuditText::StreamDirt());
        if (!T.SRGB && !(N.EndsWith(TEXT("_DirtMask")) && T.NeverStream))
            Add(10,EAuditStatus::Pass,AuditText::ValidMask());
    }
    if (NormalMap)
        Check(11,T.CompressionSettings==TC_Normalmap && !T.bFlipGreenChannel && !T.SRGB,
            AuditText::ValidNormal(),AuditText::FixNormal());
    if (N.EndsWith(TEXT("_Emissive"))) Add(11,EAuditStatus::Warn,AuditText::EmissiveEncoding());
}

void FTitanAssetChecks::Material(UMaterialInterface& Mat,bool Library)
{
    UMaterialInterface* Root=&Mat;
    TSet<UMaterialInterface*> Seen;
    while (auto* Instance=Cast<UMaterialInstance>(Root))
    {
        if (Seen.Contains(Root)) { Root=nullptr; break; }
        Seen.Add(Root);
        Root=Instance->Parent;
    }
    UMaterial* Master=Cast<UMaterial>(Root);
    const FString Kind = ApprovedMasterKind(Master);
    const bool Approved = !Kind.IsEmpty();
    Check(3,Approved,AuditText::ValidParent(),
        AuditText::FixParent());
    if (!Master) return;
    if (Master->MaterialDomain==MD_DeferredDecal && (!Approved || Kind!=TEXT("Decal")))
        Add(21,EAuditStatus::Fail,AuditText::DecalParent());
    const bool Unique=Kind!=TEXT("Env") && Kind!=TEXT("Landscape");
    const TSet<FName> Banned={"Scale_U","Scale_V","Offset_U","Offset_V","Saturation","MetallicMult","RoughMax","RoughMin","Roughness_Min","Roughness_Max"};
    int32 Bad=0;
    for (int32 Type=0; Type<NumMaterialParameterTypes; ++Type)
    {
        TArray<FMaterialParameterInfo> Infos;
        TArray<FGuid> Ids;
        Mat.GetAllParameterInfoOfType(static_cast<EMaterialParameterType>(Type),Infos,Ids);
        for (const FMaterialParameterInfo& Info : Infos)
        {
            FString Name=Info.Name.ToString();
            FName Group;
            Mat.GetGroupName(Info,Group);
            int32 Priority=0;
            if (!Group.IsNone() && Mat.GetParameterSortPriority(Info,Priority) && (Priority<0 || Priority>49))
            {
                Add(13,EAuditStatus::Fail,FText::Format(AuditText::SortPriority(),FText::AsCultureInvariant(Name),Priority));
                ++Bad;
            }
            bool Forbidden=false;
            for (FName Token : Banned)
                Forbidden |= Info.Name==Token || Name.EndsWith(TEXT("_")+Token.ToString());
            if (Forbidden || (Unique && (Name.Contains(TEXT("Layer")) || Group.ToString().Contains(TEXT("Layer")))))
            {
                Add(13,EAuditStatus::Fail,FText::Format(AuditText::BannedParameter(),FText::FromName(Group),FText::AsCultureInvariant(Name)));
                ++Bad;
            }
        }
    }
    if (!Bad) Add(13,EAuditStatus::Pass,AuditText::ValidParameters());
    if (!Approved) return;
    auto* Front=Master->GetExpressionInputForProperty(MP_FrontMaterial);
    const FString Node=(Front && Front->Expression) ? Front->Expression->GetClass()->GetName() : TEXT("");
    FString Expected=TEXT("MaterialExpressionSubstrateSlabBSDF");
    if (Kind==TEXT("Water")) Expected=TEXT("MaterialExpressionSubstrateSingleLayerWaterBSDF");
    if (Kind==TEXT("Decal")) Expected=TEXT("MaterialExpressionSubstrateConvertToDecal");
    if (Kind==TEXT("Cloth") || Kind==TEXT("Skin") || Kind==TEXT("Weapon")) Expected=TEXT("MaterialExpressionQualitySwitch");
    if (Kind==TEXT("Vehicle")) Expected=TEXT("MaterialExpressionStaticSwitch");
    Check(12,!Master->bUseMaterialAttributes && Node==Expected,FText::Format(AuditText::FrontMaterial(),FText::AsCultureInvariant(Node)),FText::Format(AuditText::FixFront(),FText::AsCultureInvariant(Expected)));
    if (Expected.EndsWith(TEXT("Switch"))) Check(24,Node==Expected,AuditText::ValidSwitch(),AuditText::FixSwitch());
    if (Kind==TEXT("Decal"))
        Check(21,Master->MaterialDomain==MD_DeferredDecal && Node==Expected,AuditText::ValidDecal(),AuditText::FixDecal());
    if (Kind==TEXT("Glass"))
    {
        FGuid Id;
        bool Active=false;
        if (Mat.GetStaticSwitchParameterValue(FMaterialParameterInfo("bUse_Parallax_Projection"),Active,Id) && Active)
        {
            UTexture* Mask=nullptr;
            if (!Mat.GetTextureParameterValue(FMaterialParameterInfo("Projection_Mask"),Mask) || !Mask)
                Add(23,EAuditStatus::Fail,AuditText::MissingProjectionMask());
            else
            {
                TextureFlag(*this,*Mask,23,!Mask->SRGB,EAuditFix::DisableSRGB,AuditText::HudGamma());
                TextureFlag(*this,*Mask,23,!Mask->NeverStream,EAuditFix::AllowStreaming,AuditText::HudStreaming());
                Check(23,Mask->CompressionSettings==TC_Masks && !Mask->VirtualTextureStreaming,
                    AuditText::ValidHud(),AuditText::FixHud());
            }
        }
    }
    if (Kind==TEXT("Foliage"))
    {
        TArray<FMaterialParameterInfo> Infos;
        TArray<FGuid> Ids;
        Mat.GetAllParameterInfoOfType(EMaterialParameterType::Texture,Infos,Ids);
        for (const auto& Info : Infos)
        {
            UTexture* T=nullptr;
            if (Mat.GetTextureParameterValue(Info,T) && T && T->VirtualTextureStreaming)
                Add(6,EAuditStatus::Fail,FText::Format(AuditText::FoliageTexture(),FText::FromName(Info.Name)));
        }
    }
    if (!Library)
    {
        if (Kind==TEXT("Env")) Add(14,EAuditStatus::Info,AuditText::EnvReview());
        if (Kind==TEXT("Prop") || Kind==TEXT("Weapon")) Add(15,EAuditStatus::Warn,AuditText::PropReview());
        if (Kind==TEXT("Vehicle")) Add(16,EAuditStatus::Warn,AuditText::VehicleReview());
        if (Kind==TEXT("Cloth")) Add(17,EAuditStatus::Warn,AuditText::ClothReview());
        if (Kind==TEXT("Skin")) Add(18,EAuditStatus::Warn,AuditText::SkinReview());
    }
}
