#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PhysicsVolume.h"
#include "TEWaterBodyActor.generated.h"
class UProceduralMeshComponent;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTextureRenderTarget2D;
class UPhysicalMaterial;

UCLASS()
class TEWATERSYSTEM_API ATEWaterBodyActor : public APhysicsVolume
{
    GENERATED_BODY()
  public:
    ATEWaterBodyActor();
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "1", Units = "cm"))
    FVector Dimensions = FVector(9000, 6500, 650);
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "2", ClampMax = "256"))
    int32 GridSegments = 80;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (Units = "cm/s"))
    FVector2D FlowVelocity = FVector2D(15, 4);
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0", Units = "cm"))
    float WaveAmplitude = 2.4f;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UMaterialInterface> SurfaceMaterial;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UPhysicalMaterial> WaterPhysicalMaterial;
    UPROPERTY(VisibleAnywhere, Category = "Water")
    TObjectPtr<UProceduralMeshComponent> Surface;
    UPROPERTY(VisibleAnywhere, Category = "Water")
    TObjectPtr<UBoxComponent> QuerySurface;
    UFUNCTION(BlueprintPure, Category = "Water")
    bool GetWaterSurfaceHeightAndNormalAt(FVector WorldLocation, float &OutHeight, FVector &OutNormal) const;
    UFUNCTION(BlueprintPure, Category = "Water")
    bool IsPointInWater(FVector WorldLocation) const;
    double BottomAt(FVector Position) const;
    void SetRippleField(UTextureRenderTarget2D *Field);
    virtual void OnConstruction(const FTransform &Transform) override;
    virtual void PostRegisterAllComponents() override;
    virtual void PostUnregisterAllComponents() override;
    virtual void BeginPlay() override;

  private:
    void BuildSurface();
    double PlaneHeight(FVector P) const;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> SurfaceMID;
};
