#pragma once
#include "Components/ActorComponent.h"
#include "TEScopeOpticDataAsset.h"
#include "TEScopeOpticComponent.generated.h"
class UMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class APlayerController;

UCLASS(ClassGroup = (Rendering), meta = (BlueprintSpawnableComponent))
class TEDUALRENDEROPTICS_API UTEScopeOpticComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEScopeOpticComponent();
    // Optical plane is mesh-local YZ, with UV origin at top left and +X forward.
    // Bind the owning local player's controller explicitly for split screen.
    void BindLens(UMeshComponent *Mesh, int32 Slot, float LocalRadiusCm, APlayerController *Viewer,
                  bool bFirstPersonProjection = false);
    void SetOpticPreset(UTEScopeOpticDataAsset *NewPreset);
    void SetADSAlpha(float Alpha);
    void SetRenderMode(ETEOpticRenderMode NewMode);
    void InjectEyeboxOffset(FVector2D NormalizedOffset);
    UPROPERTY(EditAnywhere, Category = "Optics") TObjectPtr<UTEScopeOpticDataAsset> Preset;
    UPROPERTY(Transient, VisibleInstanceOnly, Category = "Optics") TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient, VisibleInstanceOnly, Category = "Optics") TObjectPtr<UTextureRenderTarget2D> Target;
    FVector2D GetEyeboxOffset() const
    {
        return Offset;
    }
    uint64 GetCaptureCount() const
    {
        return CaptureCount;
    }
    ETEOpticRenderMode GetRenderMode() const
    {
        return Mode;
    }
    virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction *ThisTick) override;

  protected:
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    virtual void OnRegister() override;
    virtual void OnUnregister() override;

  private:
    void ReleaseCapture();
    void RestoreLens();
    void RefreshMaterial();
    TWeakObjectPtr<UMeshComponent> Lens;
    TWeakObjectPtr<APlayerController> Controller;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> Original;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MID;
    int32 SlotIndex = 0;
    float Radius = 1, ADS = 0, Elapsed = 0;
    bool bProject1P = false, bHasView = false;
    FVector2D Offset = FVector2D::ZeroVector;
    FRotator LastRotation = FRotator::ZeroRotator;
    uint64 CaptureCount = 0;
    ETEOpticRenderMode Mode = ETEOpticRenderMode::TruePiP;
};
