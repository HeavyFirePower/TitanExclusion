#pragma once
#include "Engine/DataAsset.h"
#include "TEScopeOpticDataAsset.generated.h"
class UMaterialInterface;

UENUM()
enum class ETEOpticRenderMode : uint8
{
    TruePiP,
    SinglePassFallback
};

UCLASS()
class TEDUALRENDEROPTICS_API UTEScopeOpticDataAsset : public UDataAsset
{
    GENERATED_BODY()
  public:
    UPROPERTY(EditAnywhere, Category = "Optics", meta = (ClampMin = "1", ClampMax = "32"))
    float Magnification = 4.f;
    UPROPERTY(EditAnywhere, Category = "Capture", meta = (ClampMin = "64", ClampMax = "2048"))
    int32 RenderTargetResolution = 512;
    UPROPERTY(EditAnywhere, Category = "Capture")
    ETEOpticRenderMode RenderMode = ETEOpticRenderMode::TruePiP;
    UPROPERTY(EditAnywhere, Category = "Capture", meta = (ClampMin = "1", ClampMax = "240"))
    float MaxCaptureRate = 60.f;
    UPROPERTY(EditAnywhere, Category = "Eyebox", meta = (ClampMin = ".2", ClampMax = "1.5"))
    float EyeboxRadius = 1.f;
    UPROPERTY(EditAnywhere, Category = "Eyebox", meta = (ClampMin = "0"))
    float SwaySensitivity = .038f;
    UPROPERTY(EditAnywhere, Category = "Eyebox", meta = (ClampMin = ".1"))
    float RecoveryRate = 7.f;
    UPROPERTY(EditAnywhere, Category = "Lens")
    float BarrelDistortion = .012f;
    UPROPERTY(EditAnywhere, Category = "Lens")
    float ChromaticAberration = .0015f;
    UPROPERTY(EditAnywhere, Category = "Reticle")
    FLinearColor ReticleColor = FLinearColor(.16f, .85f, .58f);
    UPROPERTY(EditAnywhere, Category = "Reticle", meta = (ClampMin = "0"))
    float ReticleIntensity = .65f;
    UPROPERTY(EditAnywhere, Category = "Lens")
    TObjectPtr<UMaterialInterface> LensMaterial;
    UPROPERTY(EditAnywhere, Category = "Lens")
    TObjectPtr<UMaterialInterface> FallbackMaterial;
};
