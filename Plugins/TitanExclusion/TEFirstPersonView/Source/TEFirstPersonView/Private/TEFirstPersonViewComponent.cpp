#include "TEFirstPersonViewComponent.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"

UTEFirstPersonViewComponent::UTEFirstPersonViewComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}
void UTEFirstPersonViewComponent::BeginPlay()
{
    Super::BeginPlay();
    TInlineComponentArray<UMeshComponent *> Meshes(GetOwner());
    for (auto *Mesh : Meshes)
    {
        for (UMaterialInterface *Material : Mesh->GetMaterials())
        {
            if (Material && Material->GetMaterial() &&
                Material->GetMaterial()->GetOutermost()->GetName().StartsWith(
                    TEXT("/TEFirstPersonView/Materials/")))
            {
                PrepareViewMesh(Mesh);
                break;
            }
        }
    }
}
void UTEFirstPersonViewComponent::PrepareViewMesh(UMeshComponent *Mesh)
{
    if (!Mesh)
        return;
    // First-person geometry is view-dependent. Use raster bounds large enough for its camera-space movement.
    Mesh->SetBoundsScale(FMath::Max(Mesh->BoundsScale, 8.f));
    Mesh->SetCastShadow(false);
    if (auto *StaticMesh = Cast<UStaticMeshComponent>(Mesh))
    {
        StaticMesh->SetForceDisableNanite(true);
        StaticMesh->SetEvaluateWorldPositionOffset(true);
        StaticMesh->SetWorldPositionOffsetDisableDistance(0);
    }
}
void UTEFirstPersonViewComponent::SetADSTransitionAlpha(float Alpha, float InterpSpeed)
{
    if (!FMath::IsFinite(Alpha) || !FMath::IsFinite(InterpSpeed))
        return;
    TargetAlpha = FMath::Clamp(Alpha, 0.f, 1.f);
    TransitionSpeed = FMath::Max(0.f, InterpSpeed);
    if (TransitionSpeed == 0)
        CurrentAlpha = TargetAlpha;
}
void UTEFirstPersonViewComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Tick)
{
    Super::TickComponent(Dt, Type, Tick);
    CurrentAlpha = FMath::Lerp(TargetAlpha, CurrentAlpha, FMath::Exp(-TransitionSpeed * FMath::Max(Dt, 0.f)));
}
float UTEFirstPersonViewComponent::GetWeaponFOV() const
{
    return FMath::Clamp(FMath::Lerp(HipFireFOV, ADSFOV, CurrentAlpha), 5.f, 165.f);
}
