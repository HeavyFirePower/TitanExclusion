#pragma once

#include "Components/DecalComponent.h"
#include "TEPooledImpactDecal.generated.h"

UCLASS(Transient, NotBlueprintable)
class UTEPooledImpactDecal final : public UDecalComponent
{
    GENERATED_BODY()
public:
    void Place(UMaterialInstance* Material, const FHitResult& Hit, float Width, float Lifetime, float FadeSeconds);

protected:
    virtual void LifeSpanCallback() override;
};

