#include "TEFirstPersonViewSubsystem.h"
#include "TEFirstPersonViewComponent.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

namespace
{
class FViewProjectionExtension final : public FWorldSceneViewExtension
{
  public:
    FViewProjectionExtension(const FAutoRegister &Register, UWorld *World)
        : FWorldSceneViewExtension(Register, World)
    {
    }
    void BeginRenderViewFamily(FSceneViewFamily &Family) override
    {
        UWorld *ActiveWorld = GetWorld();
        if (!ActiveWorld || Family.Views.IsEmpty())
            return;
        const FSceneView &View = *Family.Views[0];
        if (View.bIsSceneCapture || View.bIsReflectionCapture || View.bIsPlanarReflection ||
            !View.IsPerspectiveProjection())
            return;
#if WITH_EDITOR
        if (ActiveWorld->WorldType == EWorldType::Editor && GEditor && GEditor->GetActiveViewport() &&
            Family.RenderTarget != GEditor->GetActiveViewport())
            return;
#endif
        if (auto *Subsystem = ActiveWorld->GetSubsystem<UTEFirstPersonViewSubsystem>())
            Subsystem->UpdateFromView(View);
    }
};
FLinearColor XYZ(FVector V, float W = 0)
{
    return FLinearColor(V.X, V.Y, V.Z, W);
}
} // namespace
bool UTEFirstPersonViewSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE || Type == EWorldType::Editor ||
           Type == EWorldType::GamePreview;
}
void UTEFirstPersonViewSubsystem::Initialize(FSubsystemCollectionBase &Collection)
{
    Super::Initialize(Collection);
    if (!IsRunningCommandlet() && GetWorld()->GetNetMode() != NM_DedicatedServer)
        ViewExtension = FSceneViewExtensions::NewExtension<FViewProjectionExtension>(GetWorld());
}
void UTEFirstPersonViewSubsystem::Deinitialize()
{
    ViewExtension.Reset();
    Parameters = nullptr;
    Super::Deinitialize();
}
UTEFirstPersonViewSubsystem *UTEFirstPersonViewSubsystem::GetForWorld(UObject *Context)
{
    UWorld *World = Context ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UTEFirstPersonViewSubsystem>() : nullptr;
}
void UTEFirstPersonViewSubsystem::SetGlobalOverride(const FTEViewProjectionOverride &Values)
{
    Override = Values;
}
void UTEFirstPersonViewSubsystem::ClearGlobalOverride()
{
    Override.Reset();
}
void UTEFirstPersonViewSubsystem::UpdateFromView(const FSceneView &View)
{
    if (!Parameters)
        Parameters = LoadObject<UMaterialParameterCollection>(
            nullptr, TEXT("/TEFirstPersonView/Core/MPC_FirstPerson_View_01.MPC_FirstPerson_View_01"), nullptr,
            LOAD_NoWarn);
    if (!Parameters)
        return;
    UWorld *World = GetWorld();
    auto *Instance = World->GetParameterCollectionInstance(Parameters);
    if (!Instance)
        return;
    auto *Player = World->GetFirstPlayerController();
    APawn *Pawn = Player ? Player->GetPawn() : nullptr;
    AActor *Target = Player ? Player->GetViewTarget() : nullptr;
    auto *Settings = Target ? Target->FindComponentByClass<UTEFirstPersonViewComponent>() : nullptr;
    if (!Settings && Pawn && Target == Pawn)
        Settings = Pawn->FindComponentByClass<UTEFirstPersonViewComponent>();
    FTEViewProjectionOverride Config;
    Config.bEnabled = World->WorldType == EWorldType::Editor;
    if (Settings)
    {
        Config.bEnabled = Settings->bProjectionEnabled;
        Config.WeaponFOV = Settings->GetWeaponFOV();
        Config.DepthScale = Settings->BaseDepthScale;
    }
    if (Override)
        Config = *Override;
    const FVector Eye = View.ViewMatrices.GetViewOrigin();
    const FVector Forward = View.GetViewDirection();
    const double Near = FMath::Max(.01f, View.NearClippingDistance) + .25;
    const float Range = Settings ? FMath::Max(0.f, Settings->ProbeDistance) : 140.f;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FirstPersonWall), false, Target);
    if (Pawn)
        Query.AddIgnoredActor(Pawn);
    if (Target)
    {
        TArray<AActor *> Attached;
        Target->GetAttachedActors(Attached, true, true);
        Query.AddIgnoredActors(Attached);
    }
    FLinearColor Wall = FLinearColor::Transparent;
    const ECollisionChannel Channel = Settings ? Settings->ProbeChannel.GetValue() : ECC_Visibility;
    const bool Blocked = Config.bEnabled && Range > 0 &&
                         World->LineTraceSingleByChannel(Hit, Eye, Eye + Range * Forward, Channel, Query);
    if (Blocked)
        Wall = XYZ(Hit.ImpactNormal, FVector::DotProduct(Hit.ImpactNormal, Hit.ImpactPoint - Eye));
    const FLinearColor High = XYZ(Eye);
    Instance->SetVectorParameterValue(TEXT("CameraWorldPos"), High);
    Instance->SetVectorParameterValue(TEXT("CameraWorldPosLow"), XYZ(Eye - FVector(High.R, High.G, High.B)));
    Instance->SetVectorParameterValue(TEXT("CameraForward"), XYZ(Forward));
    Instance->SetVectorParameterValue(TEXT("CameraRight"), XYZ(View.GetViewRight()));
    Instance->SetVectorParameterValue(TEXT("CameraUp"), XYZ(View.GetViewUp()));
    Instance->SetVectorParameterValue(TEXT("WallPlane"), Wall);
    Instance->SetScalarParameterValue(TEXT("WallDistance"), Wall.A);
    const double XMultiplier = View.ViewMatrices.GetViewToClip().M[0][0];
    Instance->SetScalarParameterValue(TEXT("WorldFOVRad"),
                                      2 * FMath::Atan(1 / FMath::Max(.001, FMath::Abs(XMultiplier))));
    Instance->SetScalarParameterValue(TEXT("WeaponFOVRad"),
                                      FMath::DegreesToRadians(FMath::Clamp(Config.WeaponFOV, 5.f, 165.f)));
    const float WallWeight =
        Blocked ? FMath::Clamp(float((Hit.Distance - Near) / FMath::Max(1., Range - Near)), 0.f, 1.f) : 1.f;
    Instance->SetScalarParameterValue(TEXT("DepthScale"), FMath::Clamp(Config.DepthScale, .005f, 1.f) *
                                                              FMath::Lerp(.65f, 1.f, WallWeight));
    Instance->SetScalarParameterValue(TEXT("NearGuard"), Near);
    Instance->SetScalarParameterValue(TEXT("Enable1PProjection"), Config.bEnabled ? 1.f : 0.f);
    World->FlushDeferredParameterCollectionInstanceUpdates();
}
