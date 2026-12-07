#include "TEPooledImpactDecal.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInstance.h"

void UTEPooledImpactDecal::Place(UMaterialInstance* Material, const FHitResult& Hit, float Width, float Lifetime, float FadeSeconds)
{
    // A reused slot must not inherit an earlier placement's parent or expiry.
    SetLifeSpan(0.0f);
    DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    if (UPrimitiveComponent* Target = Hit.GetComponent())
    {
        AttachToComponent(Target, FAttachmentTransformRules::KeepWorldTransform, Hit.BoneName);
    }
    FRotator Rotation = (-Hit.ImpactNormal).Rotation();
    Rotation.Roll = FMath::FRandRange(0.0f, 360.0f);
    SetWorldLocationAndRotation(Hit.ImpactPoint, Rotation);
    const float Radius = Width * 0.5f;
    DecalSize = FVector(FMath::Max(0.25f, Radius * 0.2f), Radius, Radius);
    SetDecalMaterial(Material);
    SetFadeOut(Lifetime - FadeSeconds, FadeSeconds, false);
    SetLifeSpan(Lifetime);
    SetVisibility(true);
    MarkRenderStateDirty();
}

void UTEPooledImpactDecal::LifeSpanCallback()
{
    SetVisibility(false);
    DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    // The world owns the pool until teardown. Do not invoke UDecalComponent's destructive expiry.
}

