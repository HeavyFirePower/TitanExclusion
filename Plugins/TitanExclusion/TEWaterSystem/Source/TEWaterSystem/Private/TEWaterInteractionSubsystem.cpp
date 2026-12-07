#include "TEWaterInteractionSubsystem.h"
#include "TEWaterBodyActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderTargetPool.h"
#if WITH_EDITOR
#include "Editor.h"
#include "EditorViewportClient.h"
#endif

class FTEWaterRippleCS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FTEWaterRippleCS);
    SHADER_USE_PARAMETER_STRUCT(FTEWaterRippleCS, FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
    SHADER_PARAMETER(FIntPoint, Shift)
    SHADER_PARAMETER(uint32, Count)
    SHADER_PARAMETER_ARRAY(FVector4f, Impulses, [32])
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Previous)
    SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float2>, Next)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters &P)
    {
        return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FTEWaterRippleCS, "/Plugin/TEWaterSystem/WaterRipple.usf", "WaterRippleCS", SF_Compute);

void UTEWaterInteractionSubsystem::RegisterBody(ATEWaterBodyActor *Body)
{
    Bodies.AddUnique(Body);
}
void UTEWaterInteractionSubsystem::UnregisterBody(ATEWaterBodyActor *Body)
{
    Bodies.Remove(Body);
}
ATEWaterBodyActor *UTEWaterInteractionSubsystem::FindBody(FVector P, float Allowance) const
{
    ATEWaterBodyActor *Best = nullptr;
    double Highest = -DBL_MAX;
    for (const auto &Weak : Bodies)
        if (auto *B = Weak.Get())
        {
            float H;
            FVector N;
            if (B->GetWaterSurfaceHeightAndNormalAt(P, H, N) && P.Z <= H + Allowance && P.Z >= B->BottomAt(P) &&
                H > Highest)
            {
                Best = B;
                Highest = H;
            }
        }
    return Best;
}
void UTEWaterInteractionSubsystem::AddWaterRipple(FVector P, float R, float S)
{
    if (P.ContainsNaN() || !FMath::IsFinite(R) || R <= 0 || !FMath::IsFinite(S) || S == 0 || Pending.Num() >= 256)
        return;
    Pending.Add({FVector2D(P), FMath::Clamp(R, CellSize, 450.f), FMath::Clamp(S, -20.f, 20.f)});
}
bool UTEWaterInteractionSubsystem::EnsureFields()
{
    if (Fields[0])
        return true;
    if (!FApp::CanEverRender() || GetWorld()->GetFeatureLevel() < ERHIFeatureLevel::SM5)
        return false;
    Collection = LoadObject<UMaterialParameterCollection>(
        nullptr, TEXT("/TEWaterSystem/Materials/MPC_Water_Field_01.MPC_Water_Field_01"));
    for (auto &Field : Fields)
    {
        Field = NewObject<UTextureRenderTarget2D>(this);
        Field->ClearColor = FLinearColor::Black;
        Field->bCanCreateUAV = true;
        Field->bAutoGenerateMips = false;
        Field->AddressX = TA_Clamp;
        Field->AddressY = TA_Clamp;
        Field->Filter = TF_Bilinear;
        Field->InitCustomFormat(512, 512, PF_G16R16F, true);
        Field->UpdateResourceImmediate(true);
    }
    return true;
}
void UTEWaterInteractionSubsystem::Step(FVector2D NewOrigin)
{
    const FVector2D Offset = HasOrigin ? (NewOrigin - Origin) / CellSize : FVector2D::ZeroVector;
    // Once the windows have no overlap all source texels are zero.
    FIntPoint Shift(FMath::RoundToInt(FMath::Clamp(Offset.X, -512., 512.)),
                    FMath::RoundToInt(FMath::Clamp(Offset.Y, -512., 512.)));
    TArray<FVector4f, TInlineAllocator<32>> Hits;
    int32 Consumed = 0;
    for (const auto &I : Pending)
    {
        ++Consumed;
        const FVector2D U = (I.P - NewOrigin) / CellSize;
        if (U.X >= -I.R / CellSize && U.Y >= -I.R / CellSize && U.X < 512 + I.R / CellSize &&
            U.Y < 512 + I.R / CellSize)
            Hits.Emplace(U.X, U.Y, I.R / CellSize, I.S);
        if (Hits.Num() == 32)
            break;
    }
    if (Consumed)
        Pending.RemoveAt(0, Consumed, EAllowShrinking::No);
    auto *Src = Fields[ReadIndex]->GameThread_GetRenderTargetResource();
    ReadIndex ^= 1;
    auto *Dst = Fields[ReadIndex]->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(TEWaterStep)([Src, Dst, Shift, Hits](FRHICommandListImmediate &RHICmd) {
        FRDGBuilder Graph(RHICmd);
        auto *A =
            Graph.RegisterExternalTexture(CreateRenderTarget(Src->GetRenderTargetTexture(), TEXT("TEWater.Read")));
        auto *B = Graph.RegisterExternalTexture(
            CreateRenderTarget(Dst->GetRenderTargetTexture(), TEXT("TEWater.Write")));
        auto *P = Graph.AllocParameters<FTEWaterRippleCS::FParameters>();
        P->Shift = Shift;
        P->Count = Hits.Num();
        for (int32 i = 0; i < 32; ++i)
            P->Impulses[i] = Hits.IsValidIndex(i) ? Hits[i] : FVector4f(0, 0, 0, 0);
        P->Previous = A;
        P->Next = Graph.CreateUAV(B);
        TShaderMapRef<FTEWaterRippleCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
        FComputeShaderUtils::AddPass(Graph, RDG_EVENT_NAME("TEWater Wave Equation"), Shader, P,
                                     FIntVector(64, 64, 1));
        Graph.SetTextureAccessFinal(B, ERHIAccess::SRVMask);
        Graph.Execute();
    });
    Origin = NewOrigin;
    HasOrigin = true;
}
void UTEWaterInteractionSubsystem::Tick(float Dt)
{
    if (Bodies.IsEmpty() || GetWorld()->GetNetMode() == NM_DedicatedServer || !EnsureFields())
        return;
    FVector Eye = FVector::ZeroVector;
    bool Found = false;
    if (auto *PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
    {
        Eye = PC->PlayerCameraManager->GetCameraLocation();
        Found = true;
    }
#if WITH_EDITOR
    if (!Found && GEditor)
        for (auto *V : GEditor->GetAllViewportClients())
        {
            if (V && V->GetWorld() == GetWorld() && V->IsPerspective())
            {
                Eye = V->GetViewLocation();
                Found = true;
                if (V->Viewport == GEditor->GetActiveViewport())
                    break;
            }
        }
#endif
    if (!Found && Bodies[0].IsValid())
        Eye = Bodies[0]->GetActorLocation();
    FVector2D Window(FMath::FloorToDouble(Eye.X / CellSize) * CellSize - 256 * CellSize,
                     FMath::FloorToDouble(Eye.Y / CellSize) * CellSize - 256 * CellSize);
    constexpr float Interval = 1.f / 60.f;
    Accumulator = FMath::Min(Accumulator + Dt, 4 * Interval);
    bool Updated = false;
    while (Accumulator >= Interval)
    {
        Step(Window);
        Accumulator -= Interval;
        Updated = true;
    }
    if (!Updated)
        return;
    if (Collection)
        GetWorld()
            ->GetParameterCollectionInstance(Collection)
            ->SetVectorParameterValue(TEXT("FieldOriginSpan"),
                                      FLinearColor(Origin.X, Origin.Y, 512 * CellSize, CellSize));
    for (const auto &Weak : Bodies)
        if (auto *B = Weak.Get())
            B->SetRippleField(GetHeightField());
}
void UTEWaterInteractionSubsystem::Deinitialize()
{
    Pending.Empty();
    Bodies.Empty();
    Fields[0] = nullptr;
    Fields[1] = nullptr;
    Collection = nullptr;
    Super::Deinitialize();
}
