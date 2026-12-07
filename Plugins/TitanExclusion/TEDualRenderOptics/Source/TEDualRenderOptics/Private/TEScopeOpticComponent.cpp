#include "TEScopeOpticComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "SceneView.h"

UTEScopeOpticComponent::UTEScopeOpticComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}
void UTEScopeOpticComponent::BindLens(UMeshComponent *Mesh, int32 Slot, float LocalRadiusCm,
                                      APlayerController *Viewer, bool bFirstPersonProjection)
{
    ReleaseCapture();
    RestoreLens();
    Lens = Mesh;
    Controller = Viewer;
    SlotIndex = Slot;
    Radius = FMath::Max(.01f, LocalRadiusCm);
    bProject1P = bFirstPersonProjection;
    Original = Mesh && Slot >= 0 && Slot < Mesh->GetNumMaterials() ? Mesh->GetMaterial(Slot) : nullptr;
    bHasView = false;
    RefreshMaterial();
}
void UTEScopeOpticComponent::SetOpticPreset(UTEScopeOpticDataAsset *NewPreset)
{
    ReleaseCapture();
    Preset = NewPreset;
    if (Preset)
        Mode = Preset->RenderMode;
    RefreshMaterial();
}
void UTEScopeOpticComponent::RefreshMaterial()
{
    SetComponentTickEnabled(false);
    RestoreLens();
    if (!Lens.IsValid() || !Preset || !Controller.IsValid() || !Controller->IsLocalPlayerController() ||
        SlotIndex < 0 || SlotIndex >= Lens->GetNumMaterials())
        return;
    // A dormant lens must not request a scene-color copy in fallback mode either.
    const bool bReadSceneColor = Mode == ETEOpticRenderMode::SinglePassFallback && ADS > 0;
    auto *Mat = bReadSceneColor ? Preset->FallbackMaterial.Get() : Preset->LensMaterial.Get();
    if (!Mat)
        return;
    MID = UMaterialInstanceDynamic::Create(Mat, this);
    Lens->SetMaterial(SlotIndex, MID);
    MID->SetScalarParameterValue(TEXT("Magnification"), FMath::Clamp(Preset->Magnification, 1.f, 32.f));
    MID->SetScalarParameterValue(TEXT("Barrel_Distortion"), Preset->BarrelDistortion);
    MID->SetScalarParameterValue(TEXT("Chromatic_Aberration"), Preset->ChromaticAberration);
    MID->SetVectorParameterValue(TEXT("Reticle_Color"), Preset->ReticleColor);
    MID->SetScalarParameterValue(TEXT("Reticle_Intensity"), Preset->ReticleIntensity);
    MID->SetScalarParameterValue(TEXT("Projection_Weight"), bProject1P ? 1.f : 0.f);
    MID->SetScalarParameterValue(TEXT("ADS_Alpha"), ADS);
    Elapsed = 1.f;
    SetComponentTickEnabled(ADS > 0);
}
void UTEScopeOpticComponent::SetRenderMode(ETEOpticRenderMode NewMode)
{
    if (Mode == NewMode)
        return;
    ReleaseCapture();
    Mode = NewMode;
    RefreshMaterial();
}
void UTEScopeOpticComponent::SetADSAlpha(float Alpha)
{
    const bool bWasAiming = ADS > 0;
    ADS = FMath::Clamp(Alpha, 0.f, 1.f);
    if (Mode == ETEOpticRenderMode::SinglePassFallback && bWasAiming != (ADS > 0))
        RefreshMaterial();
    if (MID)
        MID->SetScalarParameterValue(TEXT("ADS_Alpha"), ADS);
    if (ADS == 0)
    {
        ReleaseCapture();
        Offset = FVector2D::ZeroVector;
        bHasView = false;
        Elapsed = 1.f;
    }
    SetComponentTickEnabled(ADS > 0 && MID != nullptr);
}
void UTEScopeOpticComponent::InjectEyeboxOffset(FVector2D Delta)
{
    if (ADS > 0 && !Delta.ContainsNaN())
        Offset = (Offset + Delta * ADS).GetClampedToMaxSize(.78);
}
void UTEScopeOpticComponent::RestoreLens()
{
    if (Lens.IsValid() && MID && Lens->GetMaterial(SlotIndex) == MID)
        Lens->SetMaterial(SlotIndex, Original);
    MID = nullptr;
}
void UTEScopeOpticComponent::ReleaseCapture()
{
    if (Capture)
    {
        Capture->TextureTarget = nullptr;
        Capture->DestroyComponent();
        Capture = nullptr;
    }
    if (Target)
    {
        UTexture* Placeholder = nullptr;
        if (MID && MID->GetTextureParameterDefaultValue(TEXT("Capture_Texture"),Placeholder) && Placeholder)
            MID->SetTextureParameterValue(TEXT("Capture_Texture"),Placeholder);
        Target->ReleaseResource();
        Target = nullptr;
    }
}
void UTEScopeOpticComponent::OnRegister()
{
    Super::OnRegister();
    if (Lens.IsValid())
        RefreshMaterial();
}
void UTEScopeOpticComponent::OnUnregister()
{
    SetComponentTickEnabled(false);
    ReleaseCapture();
    RestoreLens();
    Super::OnUnregister();
}
void UTEScopeOpticComponent::EndPlay(EEndPlayReason::Type Reason)
{
    SetADSAlpha(0);
    RestoreLens();
    Super::EndPlay(Reason);
}
void UTEScopeOpticComponent::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction *ThisTick)
{
    Super::TickComponent(Dt, TickType, ThisTick);
    auto *PC = Controller.Get();
    auto *Mesh = Lens.Get();
    if (!PC || !PC->IsLocalPlayerController() || !Mesh || !Preset || !MID || ADS <= 0)
    {
        SetADSAlpha(0);
        return;
    }
    auto *Local = PC->GetLocalPlayer();
    FSceneViewProjectionData Data;
    if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
        !Local->GetProjectionData(Local->ViewportClient->Viewport, Data))
        return;
    const FIntRect Rect = Data.GetConstrainedViewRect();
    if (Rect.Width() <= 0 || Rect.Height() <= 0)
        return;
    FVector Eye;
    FRotator Rotation;
    PC->GetPlayerViewPoint(Eye, Rotation);
    Offset *= FMath::Exp(-FMath::Max(.1f, Preset->RecoveryRate) * Dt);
    if (bHasView)
    {
        const FRotator Delta = (Rotation - LastRotation).GetNormalized();
        InjectEyeboxOffset(FVector2D(-Delta.Yaw, Delta.Pitch) * Preset->SwaySensitivity);
    }
    bHasView = true;
    LastRotation = Rotation;
    MID->SetVectorParameterValue(TEXT("Eyebox_Offset"), FLinearColor(Offset.X, Offset.Y, 0, 0));
    MID->SetScalarParameterValue(TEXT("Eyebox_Radius"),
                                 FMath::Max(.12f, Preset->EyeboxRadius - float(.27 * Offset.Size())));
    const FTransform Transform = Mesh->GetComponentTransform();
    double ProjectionRatio = 1.;
    if (bProject1P)
    {
        static TWeakObjectPtr<UMaterialParameterCollection> Collection;
        if (!Collection.IsValid())
            Collection = LoadObject<UMaterialParameterCollection>(
                nullptr, TEXT("/TEFirstPersonView/Core/MPC_FirstPerson_View_01.MPC_FirstPerson_View_01"));
        if (Collection.IsValid())
        {
            auto *I = GetWorld()->GetParameterCollectionInstance(Collection.Get());
            float Enabled = 0, WorldFov = 0, ModelFov = 0;
            if (I && I->GetScalarParameterValue(TEXT("Enable1PProjection"), Enabled) && Enabled > .5f &&
                I->GetScalarParameterValue(TEXT("WorldFOVRad"), WorldFov) &&
                I->GetScalarParameterValue(TEXT("WeaponFOVRad"), ModelFov))
                ProjectionRatio = FMath::Tan(.5 * WorldFov) / FMath::Max(.001, FMath::Tan(.5 * ModelFov));
        }
    }
    auto Project = [&](FVector Point, FVector2D &UV) {
        FVector2D Pixel;
        if (!FSceneView::ProjectWorldToScreen(Point, Rect, Data.ComputeViewProjectionMatrix(), Pixel))
            return false;
        UV = (Pixel - FVector2D(Rect.Min)) / FVector2D(Rect.Size());
        UV = FVector2D(.5) + (UV - FVector2D(.5)) * ProjectionRatio;
        return true;
    };
    FVector2D Center, Right, Down;
    if (!Project(Transform.GetLocation(), Center) ||
        !Project(Transform.TransformPosition(FVector(0, Radius, 0)), Right) ||
        !Project(Transform.TransformPosition(FVector(0, 0, -Radius)), Down))
    {
        ReleaseCapture();
        return;
    }
    const auto U = (Right - Center) * 2., V = (Down - Center) * 2.;
    MID->SetVectorParameterValue(TEXT("Lens_Center"), FLinearColor(Center.X, Center.Y, 0, 0));
    MID->SetVectorParameterValue(TEXT("Lens_Basis"), FLinearColor(U.X, U.Y, V.X, V.Y));
    if (Mode != ETEOpticRenderMode::TruePiP)
    {
        return;
    }
    if (!Capture)
    {
        const int32 Size = FMath::Clamp(Preset->RenderTargetResolution, 64, 2048);
        Target = NewObject<UTextureRenderTarget2D>(this);
        Target->ClearColor = FLinearColor::Black;
        Target->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
        Target->UpdateResourceImmediate(true);
        Capture = NewObject<USceneCaptureComponent2D>(GetOwner());
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = false;
        Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
        Capture->TextureTarget = Target;
        Capture->ShowFlags.SetMotionBlur(false);
        Capture->ShowFlags.SetDepthOfField(false);
        Capture->ShowFlags.SetScreenSpaceReflections(false);
        Capture->ShowFlags.SetVolumetricFog(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->HideComponent(Mesh);
        Capture->HiddenActors.Add(Mesh->GetOwner());
        Capture->RegisterComponent();
        Capture->SetComponentTickEnabled(false);
        MID->SetTextureParameterValue(TEXT("Capture_Texture"), Target);
        Elapsed = 1.f;
    }
    const double Aspect = double(Rect.Width()) / Rect.Height();
    const double Diameter = FVector2D(U.X, U.Y / Aspect).Size();
    const double Zoom = FMath::Lerp(1., double(FMath::Clamp(Preset->Magnification, 1.f, 32.f)), double(ADS));
    Capture->FOVAngle = FMath::Clamp(
        FMath::RadiansToDegrees(2. * FMath::Atan(Diameter / (Data.ProjectionMatrix.M[0][0] * Zoom))), .02,
        165.);
    // Match the eye's viewpoint to keep foreground occlusion and parallax continuous at 1x.
    const FVector Axis = Rotation
                             .RotateVector(FVector(1, (Center.X * 2. - 1.) / Data.ProjectionMatrix.M[0][0],
                                                   (1. - Center.Y * 2.) / Data.ProjectionMatrix.M[1][1]))
                             .GetSafeNormal();
    Capture->SetWorldLocationAndRotation(
        Eye, FRotationMatrix::MakeFromXY(Axis, Transform.GetUnitAxis(EAxis::Y)).Rotator());
    Elapsed += Dt;
    const float Period = 1.f / FMath::Clamp(Preset->MaxCaptureRate, 1.f, 240.f);
    if (Elapsed >= Period)
    {
        Capture->CaptureScene();
        ++CaptureCount;
        Elapsed = FMath::Fmod(Elapsed, Period);
    }
}
