#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TEFirstPersonViewComponent.generated.h"

class UMeshComponent;

UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class TEFIRSTPERSONVIEW_API UTEFirstPersonViewComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEFirstPersonViewComponent();
    UPROPERTY(EditAnywhere, Category = "Viewmodel")
    bool bProjectionEnabled = true;
    UPROPERTY(EditAnywhere, Category = "Viewmodel", meta = (ClampMin = "5", ClampMax = "165", Units = "deg"))
    float HipFireFOV = 55;
    UPROPERTY(EditAnywhere, Category = "Viewmodel", meta = (ClampMin = "5", ClampMax = "165", Units = "deg"))
    float ADSFOV = 38;
    UPROPERTY(EditAnywhere, Category = "Viewmodel", meta = (ClampMin = "0.005", ClampMax = "1"))
    float BaseDepthScale = .18f;
    UPROPERTY(EditAnywhere, Category = "Wall", meta = (ClampMin = "0", Units = "cm"))
    float ProbeDistance = 140;
    UPROPERTY(EditAnywhere, Category = "Wall")
    TEnumAsByte<ECollisionChannel> ProbeChannel = ECC_Visibility;
    UFUNCTION(BlueprintCallable, Category = "Viewmodel")
    void SetADSTransitionAlpha(float Alpha, float InterpSpeed);
    UFUNCTION(BlueprintPure, Category = "Viewmodel")
    float GetWeaponFOV() const;
    // Call when attaching a new first-person mesh, including meshes spawned after BeginPlay.
    UFUNCTION(BlueprintCallable, Category = "Viewmodel")
    void PrepareViewMesh(UMeshComponent *Mesh);
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction *ThisTick) override;

  private:
    float TargetAlpha = 0;
    float CurrentAlpha = 0;
    float TransitionSpeed = 10;
};
