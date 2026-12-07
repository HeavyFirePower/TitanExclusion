#include "TitanAuditChecks.h"
#include "AuditText.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"

namespace
{
struct FRangeCounts
{
    int64 Visible = 0, Dark = 0, Dielectric = 0, Bright = 0;
};

// Compare luminance in linear light against the exact sRGB code points. The
// linear values in the art manual are rounded and are not independent limits.
void MeasureBlock(FImage& Color, FImage* ORM, FRangeCounts& Counts)
{
    const double Low = FLinearColor::FromSRGBColor(FColor(30,30,30)).R;
    const double High = FLinearColor::FromSRGBColor(FColor(243,243,243)).R;
    const bool HighPrecisionSRGB = Color.Format == ERawImageFormat::RGBA16 || Color.Format == ERawImageFormat::G16;
    if (Color.Format == ERawImageFormat::BGRA8 || Color.Format == ERawImageFormat::G8) Color.GammaSpace=EGammaSpace::sRGB;
    // Integer source Albedo is encoded sRGB; float source values are linear.
    static const TArray<float> Decode16 = [] {
        TArray<float> Table;
        Table.Reserve(65536);
        for (int32 Code=0; Code<=65535; ++Code)
        {
            const double V=Code/65535.;
            Table.Add(V<=0.04045 ? V/12.92 : FMath::Pow((V+0.055)/1.055,2.4));
        }
        return Table;
    }();
    float MetalBoundary=0.5f;
    if (ORM && (ORM->Format==ERawImageFormat::BGRA8 || ORM->Format==ERawImageFormat::G8)) MetalBoundary=128.f/255.f;
    if (ORM && (ORM->Format==ERawImageFormat::RGBA16 || ORM->Format==ERawImageFormat::G16)) MetalBoundary=32768.f/65535.f;
    if (ORM) ORM->GammaSpace = EGammaSpace::Linear; // Packed B is data even if Rule 10 finds a bad flag.
    for (int32 Y = 0; Y < Color.SizeY; ++Y)
    {
        const int32 MaskY = ORM ? (int64(2)*Y+1)*ORM->SizeY/(int64(2)*Color.SizeY) : 0;
        for (int32 X = 0; X < Color.SizeX; ++X)
        {
            FLinearColor P = Color.GetOnePixelLinear(X,Y);
            if (P.A <= 0.f) continue;
            if (HighPrecisionSRGB)
            {
                P.R=Decode16[FMath::RoundToInt(P.R*65535)];
                P.G=Decode16[FMath::RoundToInt(P.G*65535)];
                P.B=Decode16[FMath::RoundToInt(P.B*65535)];
            }
            const double Luminance = 0.2126*P.R + 0.7152*P.G + 0.0722*P.B;
            ++Counts.Visible;
            Counts.Dark += Luminance < Low - 1.e-8;
            if (ORM)
            {
                const int32 MaskX = (int64(2)*X+1)*ORM->SizeX/(int64(2)*Color.SizeX);
                if (ORM->GetOnePixelLinear(MaskX,MaskY).B > MetalBoundary) continue;
            }
            ++Counts.Dielectric;
            Counts.Bright += Luminance > High + 1.e-8;
        }
    }
}

EAuditStatus Severity(int64 Outside, int64 Total)
{
    if (100*Outside > 15*Total) return EAuditStatus::Fail;
    if (100*Outside > 5*Total) return EAuditStatus::Warn;
    return EAuditStatus::Pass;
}

FText Percentage(int64 Outside, int64 Total)
{
    FNumberFormattingOptions Options;
    Options.SetMinimumFractionalDigits(3).SetMaximumFractionalDigits(3);
    return FText::AsNumber(100.0*Outside/Total, &Options);
}
}

void FTitanAssetChecks::Albedo(UTexture2D& Texture)
{
    const FString Stem = Texture.GetName().LeftChop(3);
    const FString MaskName = Stem + TEXT("_ORM");
    const FString MaskPackage = Asset.PackagePath.ToString() / MaskName;
    const FAssetData MaskAsset = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get()
        .GetAssetByObjectPath(FSoftObjectPath(MaskPackage + TEXT(".") + MaskName));
    UTexture2D* Mask = MaskAsset.IsValid() ? Cast<UTexture2D>(MaskAsset.GetAsset()) : nullptr;
    TMap<FIntPoint,int32> MaskTiles;
    if (Mask && Mask->Source.IsValid())
    {
        for (int32 I=0; I<Mask->Source.GetNumBlocks(); ++I)
        {
            FTextureSourceBlock Tile;
            Mask->Source.GetBlock(I, Tile);
            MaskTiles.Add(FIntPoint(Tile.BlockX,Tile.BlockY), I);
        }
    }
    FRangeCounts Counts;
    bool MissingColor = !Texture.Source.IsValid();
    bool MissingMask = false;
    if (!MissingColor)
    {
        for (int32 I=0; I<Texture.Source.GetNumBlocks(); ++I)
        {
            FImage Color, ORM;
            if (!Texture.Source.GetMipImage(Color,I,0,0) || Color.NumSlices!=1 || Color.SizeX<=0 || Color.SizeY<=0)
            {
                MissingColor = true;
                continue;
            }
            FTextureSourceBlock Tile;
            Texture.Source.GetBlock(I,Tile);
            const int32* Index = MaskTiles.Find(FIntPoint(Tile.BlockX,Tile.BlockY));
            const bool HasMask = Index && Mask->Source.GetMipImage(ORM,*Index,0,0)
                && ORM.NumSlices==1 && ORM.SizeX>0 && ORM.SizeY>0;
            MissingMask |= MaskAsset.IsValid() && !HasMask;
            MeasureBlock(Color,HasMask ? &ORM : nullptr,Counts);
        }
    }
    if (MissingColor)
    {
        Add(26,EAuditStatus::Warn,AuditText::AlbedoSourceMissing());
        return; // Incomplete denominators cannot establish a threshold violation.
    }
    if (Counts.Visible == 0)
    {
        Add(26,EAuditStatus::Info,AuditText::AlbedoTransparent());
        return;
    }
    auto Record=[&](int64 Outside,int64 Total,const FText& Label,const FText& Advice)
    {
        const EAuditStatus Status=Severity(Outside,Total);
        Add(26,Status,FText::Format(AuditText::AlbedoMeasurement(), Label, Outside, Total,
            Percentage(Outside,Total), Status==EAuditStatus::Pass ? FText::GetEmpty() : Advice));
    };
    Record(Counts.Dark,Counts.Visible,AuditText::AlbedoDark(),AuditText::AlbedoDarkAdvice());
    if (MissingMask)
        Add(26,MaskAsset.IsValid() ? EAuditStatus::Warn : EAuditStatus::Info,
            FText::Format(AuditText::AlbedoMissingMask(),FText::AsCultureInvariant(MaskPackage)));
    else if (Counts.Dielectric)
        Record(Counts.Bright,Counts.Dielectric,AuditText::AlbedoBright(),AuditText::AlbedoBrightAdvice());
    else
        Add(26,EAuditStatus::Pass,AuditText::AlbedoAllMetal());
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitanAlbedoRangeTest,"TitanExclusion.AssetAudit.AlbedoRange",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTitanAlbedoRangeTest::RunTest(const FString&)
{
    FImage Color(100,1,ERawImageFormat::BGRA8,EGammaSpace::sRGB);
    FImage Mask(2,1,ERawImageFormat::BGRA8,EGammaSpace::sRGB);
    Mask.AsBGRA8()[0]=FColor(255,255,128);
    Mask.AsBGRA8()[1]=FColor(0,0,129);
    for (int32 I=0; I<100; ++I) Color.AsBGRA8()[I]=FColor::White;
    auto Gray=[&](int32 I,uint8 V){Color.AsBGRA8()[I]=FColor(V,V,V);};
    Gray(0,29); Gray(1,30); Gray(2,243); Gray(3,244);
    Color.AsBGRA8()[4]=FColor(0,0,0,0);
    Color.AsBGRA8()[5]=FColor(0,0,0,1);
    FRangeCounts C;
    MeasureBlock(Color,&Mask,C);
    TestEqual(TEXT("Nonzero alpha only"),C.Visible,int64(99));
    TestEqual(TEXT("Strict dark threshold"),C.Dark,int64(2));
    TestEqual(TEXT("UV centre matched dielectric denominator"),C.Dielectric,int64(49));
    TestEqual(TEXT("Strict bright threshold and metallic exemption"),C.Bright,int64(45));
    TestTrue(TEXT("5% passes"),Severity(5,100)==EAuditStatus::Pass);
    TestTrue(TEXT("6% warns"),Severity(6,100)==EAuditStatus::Warn);
    TestTrue(TEXT("15% warns"),Severity(15,100)==EAuditStatus::Warn);
    TestTrue(TEXT("16% fails"),Severity(16,100)==EAuditStatus::Fail);
    FRangeCounts NoMask;
    MeasureBlock(Color,nullptr,NoMask);
    TestEqual(TEXT("Missing mask preserves dark check"),NoMask.Dark,C.Dark);
    TestEqual(TEXT("No ORM uses all visible pixels"),NoMask.Dielectric,C.Visible);
    TestEqual(TEXT("No ORM includes bright pixels from both halves"),NoMask.Bright,int64(95));
    return true;
}
#endif
