#pragma once
#include "Engine/StaticMeshActor.h"
#include "TEWeatherDustReceiver.generated.h"

class UMaterialParameterCollection;
UCLASS()
class TEWEATHERSYSTEM_API ATEWeatherDustReceiver : public AStaticMeshActor
{
    GENERATED_BODY()
public:
    ATEWeatherDustReceiver();
    UPROPERTY(EditAnywhere, Category="Dust") TObjectPtr<UMaterialInterface> SurfaceMaterial;
    UPROPERTY(EditAnywhere, Category="Dust") TObjectPtr<UMaterialParameterCollection> EffectsCollection;
    UPROPERTY(EditAnywhere, Category="Dust", meta=(ClampMin="0",ClampMax="1")) float Sensitivity=1.f;
    virtual void Tick(float DeltaSeconds) override;
    virtual bool ShouldTickIfViewportsOnly() const override { return true; }
private:
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Surface;
};
