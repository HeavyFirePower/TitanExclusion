#include "TEWaterBodyActor.h"
#include "TEWaterInteractionSubsystem.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/BrushComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/TextureRenderTarget2D.h"

ATEWaterBodyActor::ATEWaterBodyActor()
{
    SetActorHiddenInGame(false);
    bWaterVolume = true;
    FluidFriction = .26f;
    GetBrushComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetBrushComponent()->SetGenerateOverlapEvents(false);
    Surface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OpticalSurface"));
    Surface->SetupAttachment(RootComponent);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCastShadow(false);
    Surface->bAffectDistanceFieldLighting = false;
    QuerySurface = CreateDefaultSubobject<UBoxComponent>(TEXT("WaterTrace"));
    QuerySurface->SetupAttachment(RootComponent);
    QuerySurface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    QuerySurface->SetCollisionResponseToAllChannels(ECR_Ignore);
    QuerySurface->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    QuerySurface->SetGenerateOverlapEvents(false);
}
double ATEWaterBodyActor::PlaneHeight(FVector P) const
{
    const FVector Up = GetActorUpVector(), C = GetActorLocation();
    return C.Z - ((P.X - C.X) * Up.X + (P.Y - C.Y) * Up.Y) / FMath::Max(.001, Up.Z);
}
double ATEWaterBodyActor::BottomAt(FVector P) const
{
    return PlaneHeight(P) - Dimensions.Z * FMath::Abs(GetActorScale3D().Z);
}
bool ATEWaterBodyActor::GetWaterSurfaceHeightAndNormalAt(FVector P, float &H, FVector &N) const
{
    const FTransform Transform = GetActorTransform();
    const double Z = PlaneHeight(P);
    const FVector Local = Transform.InverseTransformPosition(FVector(P.X, P.Y, Z));
    if (GetActorUpVector().Z <= .01 || Dimensions.X <= 0 || Dimensions.Y <= 0 ||
        FMath::Abs(Local.X) > Dimensions.X * .5 || FMath::Abs(Local.Y) > Dimensions.Y * .5)
    {
        H = Z;
        N = GetActorUpVector();
        return false;
    }
    // WPO executes at the grid vertices. Interpolate the same rendered triangle for gameplay queries.
    const int32 Cells = FMath::Clamp(GridSegments, 2, 256);
    const double GridX = (Local.X / Dimensions.X + .5) * Cells;
    const double GridY = (Local.Y / Dimensions.Y + .5) * Cells;
    const int32 X = FMath::Clamp(FMath::FloorToInt(GridX), 0, Cells - 1);
    const int32 Y = FMath::Clamp(FMath::FloorToInt(GridY), 0, Cells - 1);
    const double Fx = GridX - X, Fy = GridY - Y;
    const double T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0;
    auto Vertex = [&](int32 I, int32 J) {
        FVector V = Transform.TransformPosition(
            FVector((double(I) / Cells - .5) * Dimensions.X, (double(J) / Cells - .5) * Dimensions.Y, 0));
        V.Z += WaveAmplitude * (FMath::Sin(V.X * .009 + V.Y * .004 + T * 1.15) +
                                .42 * FMath::Sin(V.Y * .014 - V.X * .002 + T * 1.71));
        return V;
    };
    const FVector East = Vertex(X + 1, Y), North = Vertex(X, Y + 1);
    const bool Lower = Fx + Fy <= 1;
    const FVector Corner = Lower ? Vertex(X, Y) : Vertex(X + 1, Y + 1);
    const double W1 = Lower ? Fx : 1 - Fy, W2 = Lower ? Fy : 1 - Fx;
    H = Corner.Z * (1 - W1 - W2) + East.Z * W1 + North.Z * W2;
    N = FVector::CrossProduct(East - Corner, North - Corner).GetSafeNormal();
    if (N.Z < 0)
        N = -N;
    return true;
}
bool ATEWaterBodyActor::IsPointInWater(FVector P) const
{
    float H;
    FVector N;
    return GetWaterSurfaceHeightAndNormalAt(P, H, N) && P.Z <= H && P.Z >= BottomAt(P);
}
void ATEWaterBodyActor::BuildSurface()
{
    if (!SurfaceMaterial)
        SurfaceMaterial = LoadObject<UMaterialInterface>(
            nullptr, TEXT("/TEWaterSystem/Materials/MI_Water_TacticalLake_01.MI_Water_TacticalLake_01"), nullptr,
            LOAD_NoWarn);
    if (!WaterPhysicalMaterial)
        WaterPhysicalMaterial = LoadObject<UPhysicalMaterial>(
            nullptr, TEXT("/TEImpactFX/PhysicalMaterials/PM_Surface_Water_01.PM_Surface_Water_01"));
    QuerySurface->SetBoxExtent(FVector(Dimensions.X * .5, Dimensions.Y * .5, 1));
    QuerySurface->SetRelativeLocation(FVector(0, 0, -1));
    QuerySurface->SetPhysMaterialOverride(WaterPhysicalMaterial);
    int32 Count = FMath::Clamp(GridSegments, 2, 256);
    TArray<FVector> V, Normals;
    TArray<FVector2D> UV;
    TArray<int32> I;
    TArray<FProcMeshTangent> Tangents;
    int32 Side = Count + 1;
    V.Reserve(Side * Side);
    Normals.Reserve(Side * Side);
    UV.Reserve(Side * Side);
    Tangents.Reserve(Side * Side);
    I.Reserve(Count * Count * 6);
    for (int32 y = 0; y <= Count; ++y)
        for (int32 x = 0; x <= Count; ++x)
        {
            FVector2D U(double(x) / Count, double(y) / Count);
            UV.Add(U);
            V.Emplace((U.X - .5) * Dimensions.X, (U.Y - .5) * Dimensions.Y, 0);
            Normals.Add(FVector::UpVector);
            Tangents.Emplace(FVector::ForwardVector, false);
            if (x < Count && y < Count)
            {
                int32 a = y * Side + x;
                I.Append({a, a + Side, a + 1, a + 1, a + Side, a + Side + 1});
            }
        }
    Surface->CreateMeshSection_LinearColor(0, V, I, Normals, UV, TArray<FLinearColor>(), Tangents, false);
    if (SurfaceMaterial)
    {
        SurfaceMID = UMaterialInstanceDynamic::Create(SurfaceMaterial, this);
        SurfaceMID->SetFlags(RF_Transient);
        SurfaceMID->SetScalarParameterValue(TEXT("WaveAmplitude"), WaveAmplitude);
        SurfaceMID->SetVectorParameterValue(TEXT("FlowVelocity"),
                                            FLinearColor(FlowVelocity.X, FlowVelocity.Y, 0, 0));
        Surface->SetMaterial(0, SurfaceMID);
    }
}
void ATEWaterBodyActor::SetRippleField(UTextureRenderTarget2D *Field)
{
    if (SurfaceMID)
        SurfaceMID->SetTextureParameterValue(TEXT("RippleField"), Field);
}
void ATEWaterBodyActor::OnConstruction(const FTransform &T)
{
    Super::OnConstruction(T);
    BuildSurface();
}
void ATEWaterBodyActor::BeginPlay()
{
    Super::BeginPlay();
    BuildSurface();
    if (auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>())
        S->RegisterBody(this);
}
void ATEWaterBodyActor::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (!IsTemplate() && GetWorld() && GetWorld()->WorldType == EWorldType::Editor && SurfaceMaterial &&
        !SurfaceMID)
        BuildSurface();
    if (!IsTemplate() && GetWorld())
        if (auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>())
            S->RegisterBody(this);
}
void ATEWaterBodyActor::PostUnregisterAllComponents()
{
    if (GetWorld())
        if (auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>())
            S->UnregisterBody(this);
    Super::PostUnregisterAllComponents();
}
