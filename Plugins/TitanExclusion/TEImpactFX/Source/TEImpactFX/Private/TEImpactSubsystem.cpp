#include "TEImpactSubsystem.h"
#include "TEImpactConfigDataAsset.h"
#include "TEPooledImpactDecal.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

bool UTEImpactSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UTEImpactSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (InWorld.GetNetMode() == NM_DedicatedServer || !Decals.IsEmpty()) return;

    Config = LoadObject<UTEImpactConfigDataAsset>(nullptr, TEXT("/TEImpactFX/Presets/DA_Impact_Config_01.DA_Impact_Config_01"));
    if (!Config) return;
    const int32 Capacity = FMath::Clamp(Config->PoolCapacity, 1, 1024);
    Decals.Reserve(Capacity);
    Particles.Reserve(Capacity);
    for (int32 Index = 0; Index < Capacity; ++Index)
    {
        UTEPooledImpactDecal* Decal = NewObject<UTEPooledImpactDecal>(this, NAME_None, RF_Transient);
        Decal->SetVisibility(false);
        Decal->SetAbsolute(false, false, true);
        Decal->RegisterComponentWithWorld(&InWorld);
        Decals.Add(Decal);

        UNiagaraComponent* FX = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
        FX->SetAutoActivate(false);
        FX->SetAutoDestroy(false);
        FX->RegisterComponentWithWorld(&InWorld);
        Particles.Add(FX);
    }
}

void UTEImpactSubsystem::Deinitialize()
{
    for (UTEPooledImpactDecal* Decal : Decals)
    {
        Decal->SetLifeSpan(0.0f);
        Decal->DestroyComponent();
    }
    for (UNiagaraComponent* FX : Particles) FX->DestroyComponent();
    Decals.Reset();
    Particles.Reset();
    Config = nullptr;
    Super::Deinitialize();
}

void UTEImpactSubsystem::SpawnImpactAtHit(const FHitResult& Hit, float Scale)
{
    SpawnFeedback(Hit, Scale, false);
}

void UTEImpactSubsystem::SpawnFootstepAtHit(const FHitResult& Hit)
{
    SpawnFeedback(Hit, 1.0f, true);
}

void UTEImpactSubsystem::SpawnFeedback(const FHitResult& Hit, float Scale, bool bFootstep)
{
    if (!Config || Decals.IsEmpty() || !Hit.bBlockingHit || !FMath::IsFinite(Scale) || Scale <= 0.0f
        || Hit.ImpactPoint.ContainsNaN() || Hit.ImpactNormal.ContainsNaN() || Hit.ImpactNormal.IsNearlyZero()) return;
    if (const UPrimitiveComponent* Target = Hit.GetComponent(); Target && Target->GetWorld() != GetWorld()) return;

    const FTEImpactSurfaceRule& Rule = Config->ResolveSurface(Hit.PhysMaterial.Get());
    const FTEImpactFeedback& Feedback = bFootstep ? Rule.Footstep : Rule.Impact;
    const FTEImpactFeedback& Fallback = bFootstep ? Config->DefaultRule.Footstep : Config->DefaultRule.Impact;
    const FTEImpactFeedback& DecalSettings = (!Feedback.DecalMaterial && Rule.bInheritEmptySlots) ? Fallback : Feedback;
    UMaterialInstance* Material = DecalSettings.DecalMaterial;
    if (Material && Material->GetMaterial() && Material->GetMaterial()->MaterialDomain == MD_DeferredDecal)
    {
        const FVector2D Range = DecalSettings.SizeRangeCm;
        const float Width = FMath::Max(0.01f, static_cast<float>(FMath::RandRange(FMath::Min(Range.X, Range.Y), FMath::Max(Range.X, Range.Y)))) * Scale;
        const float Lifetime = FMath::Max(0.01f, DecalSettings.Lifetime);
        UTEPooledImpactDecal* Decal = Decals[NextDecal];
        NextDecal = (NextDecal + 1) % Decals.Num();
        Decal->Place(Material, Hit, Width, Lifetime, FMath::Clamp(DecalSettings.FadeOutDuration, 0.0f, Lifetime));
    }

    UNiagaraSystem* System = Feedback.Particles;
    if (!System && Rule.bInheritEmptySlots) System = Fallback.Particles;
    if (System)
    {
        UNiagaraComponent* FX = Particles[NextParticle];
        NextParticle = (NextParticle + 1) % Particles.Num();
        FX->DeactivateImmediate();
        if (FX->GetAsset() != System) FX->SetAsset(System);
        FX->SetWorldLocationAndRotation(Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
        FX->SetWorldScale3D(FVector(Scale));
        FX->Activate(true);
    }
}
