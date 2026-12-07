#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TEWaterComponents.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UNiagaraSystem;
class APhysicsVolume;
class UCharacterMovementComponent;
class ATEWaterBodyActor;
UENUM(BlueprintType)
enum class ETEWaterDepth : uint8
{
    Dry,
    ShallowWading,
    DeepWading,
    Swimming
};
DECLARE_MULTICAST_DELEGATE_OneParam(FTEWaterToggle, bool);
DECLARE_MULTICAST_DELEGATE_OneParam(FTEWaterDepthChanged, ETEWaterDepth);
DECLARE_MULTICAST_DELEGATE_OneParam(FTEWaterOxygenChanged, float);

UCLASS(ClassGroup = (Water), meta = (BlueprintSpawnableComponent))
class TEWATERSYSTEM_API UTEWaterCameraComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEWaterCameraComponent();
    FTEWaterToggle OnCameraSubmergedChanged;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UMaterialInterface> UnderwaterMaterial;
    UPROPERTY(VisibleInstanceOnly, Category = "Water")
    bool bSubmerged = false;
    UPROPERTY(VisibleInstanceOnly, Category = "Water")
    float ImmersionBlend = 0;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Tick) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void UpdateAt(FVector Location, float Dt);

  private:
    UPROPERTY(Transient)
    TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Lens;
};

UCLASS(ClassGroup = (Water), meta = (BlueprintSpawnableComponent))
class TEWATERSYSTEM_API UTEWaterBuoyancyComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEWaterBuoyancyComponent();
    UPROPERTY(EditAnywhere, Category = "Water")
    TArray<FVector> SamplePoints;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "1", Units = "cm"))
    float SampleRadius = 34;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0"))
    float DisplacedVolumeM3 = .4f;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0"))
    float WaterDensity = 1000;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0"))
    float Drag = 1.7f;
    UPROPERTY(VisibleInstanceOnly, Category = "Water")
    float ImmersedFraction = 0;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Tick) override;
};

UCLASS(ClassGroup = (Water), meta = (BlueprintSpawnableComponent))
class TEWATERSYSTEM_API UTEMovementWaterBridgeComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEMovementWaterBridgeComponent();
    FTEWaterDepthChanged OnWaterDepthChanged;
    FTEWaterToggle OnStowWeaponChanged;
    FTEWaterOxygenChanged OnOxygenChanged;
    UPROPERTY(VisibleInstanceOnly, Category = "Water")
    ETEWaterDepth DepthState = ETEWaterDepth::Dry;
    UPROPERTY(VisibleInstanceOnly, Category = "Water")
    float Oxygen = 1.f;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "1"))
    float BreathSeconds = 45.f;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0", ClampMax = "1"))
    float ShallowSpeedFactor = .78f;
    UPROPERTY(EditAnywhere, Category = "Water", meta = (ClampMin = "0", ClampMax = "1"))
    float DeepSpeedFactor = .48f;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UNiagaraSystem> Splash;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UNiagaraSystem> Wake;
    UPROPERTY(EditAnywhere, Category = "Water")
    TObjectPtr<UNiagaraSystem> Bubbles;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Tick) override;

  private:
    void ReleaseSwimming();
    UPROPERTY(Transient)
    TObjectPtr<UCharacterMovementComponent> Move;
    TWeakObjectPtr<APhysicsVolume> PreviousVolume;
    TWeakObjectPtr<ATEWaterBodyActor> SwimmingBody;
    float DryWalkSpeed = 0, WakeClock = 0, BubbleClock = 0;
    bool PreviousUpdate = true, OwnsSwimming = false, PreviousCanSwim = false;
};
