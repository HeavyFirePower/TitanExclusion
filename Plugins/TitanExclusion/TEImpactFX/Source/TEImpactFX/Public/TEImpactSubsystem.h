#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TEImpactSubsystem.generated.h"

class UNiagaraComponent;
class UTEImpactConfigDataAsset;
class UTEPooledImpactDecal;
struct FHitResult;

UCLASS()
class TEIMPACTFX_API UTEImpactSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    void SpawnImpactAtHit(const FHitResult& Hit, float Scale = 1.0f);
    void SpawnFootstepAtHit(const FHitResult& Hit);

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    void SpawnFeedback(const FHitResult& Hit, float Scale, bool bFootstep);

    UPROPERTY(Transient)
    TObjectPtr<UTEImpactConfigDataAsset> Config;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTEPooledImpactDecal>> Decals;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UNiagaraComponent>> Particles;

    int32 NextDecal = 0;
    int32 NextParticle = 0;

    friend class FTEImpactPoolTest;
    friend class FTEImpactEmptyTest;
};
