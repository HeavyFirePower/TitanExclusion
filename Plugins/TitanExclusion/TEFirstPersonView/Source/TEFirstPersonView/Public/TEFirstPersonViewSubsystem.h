#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TEFirstPersonViewSubsystem.generated.h"

class ISceneViewExtension;
class FSceneView;
class UMaterialParameterCollection;

USTRUCT(BlueprintType)
struct TEFIRSTPERSONVIEW_API FTEViewProjectionOverride
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projection")
    bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projection", meta = (ClampMin = "5", ClampMax = "165"))
    float WeaponFOV = 55;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projection",
              meta = (ClampMin = "0.005", ClampMax = "1"))
    float DepthScale = .18f;
};

UCLASS()
class TEFIRSTPERSONVIEW_API UTEFirstPersonViewSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
  public:
    void Initialize(FSubsystemCollectionBase &Collection) override;
    void Deinitialize() override;
    bool DoesSupportWorldType(EWorldType::Type Type) const override;
    UFUNCTION(BlueprintCallable, Category = "Projection")
    void SetGlobalOverride(const FTEViewProjectionOverride &Values);
    UFUNCTION(BlueprintCallable, Category = "Projection")
    void ClearGlobalOverride();
    UFUNCTION(BlueprintPure, Category = "Projection", meta = (WorldContext = "Context"))
    static UTEFirstPersonViewSubsystem *GetForWorld(UObject *Context);
    void UpdateFromView(const FSceneView &View);

  private:
    TSharedPtr<ISceneViewExtension, ESPMode::ThreadSafe> ViewExtension;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialParameterCollection> Parameters;
    TOptional<FTEViewProjectionOverride> Override;
};
