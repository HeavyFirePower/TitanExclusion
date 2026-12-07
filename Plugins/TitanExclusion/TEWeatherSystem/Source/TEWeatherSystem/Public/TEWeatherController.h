#pragma once
#include "GameFramework/Actor.h"
#include "Containers/Ticker.h"
#include "TEWeatherPresetDataAsset.h"
#include "TEWeatherController.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialParameterCollection;
class UMaterialInterface;
class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UVolumetricCloudComponent;
class UExponentialHeightFogComponent;
class APostProcessVolume;

UCLASS()
class TEWEATHERSYSTEM_API ATEWeatherController : public AActor
{
    GENERATED_BODY()
public:
    ATEWeatherController();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather") TObjectPtr<UTEWeatherPresetDataAsset> Preset;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather") TArray<TObjectPtr<UTEWeatherPresetDataAsset>> StandardPresets;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time", meta=(ClampMin="0", ClampMax="24")) float TimeOfDay = 15.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time") float SunAzimuth = 32.f;
    UPROPERTY(EditAnywhere, Category="Time", meta=(ClampMin="0")) float DayLengthMinutes = 0.f;
    UPROPERTY(EditAnywhere, Category="Weather") bool bPreviewInEditor = true;
    UPROPERTY(EditAnywhere, Category="Exposure", meta=(ClampMin="100", Units="cm")) float RoofTraceHeight = 3000.f;
    UPROPERTY(EditAnywhere, Category="Exposure") TEnumAsByte<ECollisionChannel> RoofTraceChannel = ECC_Visibility;
    UPROPERTY(EditAnywhere, Category="Atmosphere") TObjectPtr<UMaterialInterface> CloudMaterial;
    UPROPERTY(EditAnywhere, Category="Atmosphere") TObjectPtr<UMaterialInterface> LensMaterial;
    UPROPERTY(EditAnywhere, Category="Particles") TObjectPtr<UNiagaraSystem> RainSystem;
    UPROPERTY(EditAnywhere, Category="Particles") TObjectPtr<UNiagaraSystem> DustSystem;
    UPROPERTY(EditAnywhere, Category="Collections") TObjectPtr<UMaterialParameterCollection> WeatherCollection;
    UPROPERTY(EditAnywhere, Category="Collections") TObjectPtr<UMaterialParameterCollection> EffectsCollection;
    UPROPERTY(VisibleAnywhere, Category="Particles") TObjectPtr<UNiagaraComponent> Rain;
    UPROPERTY(VisibleAnywhere, Category="Particles") TObjectPtr<UNiagaraComponent> Dust;
    UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category="Status") float OutdoorExposure = 1.f;
    UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category="Status") FTEWeatherState CurrentWeather;
    UFUNCTION(BlueprintCallable, Category="Weather") void TransitionToWeather(UTEWeatherPresetDataAsset* Target, float Duration);
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void PostLoad() override;
#if WITH_EDITOR
    virtual void PostRegisterAllComponents() override;
    virtual void PostUnregisterAllComponents() override;
#endif

private:
#if WITH_EDITOR
    FTSTicker::FDelegateHandle PreviewTicker;
#endif
    void Advance(float DeltaSeconds);
    void BindEnvironment();
    void Apply(float DeltaSeconds);
    bool GetCameraPosition(FVector& Position) const;
    void ApplyParticles(UNiagaraComponent* Component, UNiagaraSystem* System, float Rate, const FVector& Velocity, const FVector& Camera);
    TWeakObjectPtr<UDirectionalLightComponent> Sun;
    TWeakObjectPtr<USkyLightComponent> Sky;
    TWeakObjectPtr<USkyAtmosphereComponent> Atmosphere;
    TWeakObjectPtr<UVolumetricCloudComponent> Clouds;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CloudInstance;
    TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
    TWeakObjectPtr<APostProcessVolume> Post;
    FTEWeatherState From, To;
    float Elapsed = 0, DurationSeconds = 0, GustPhase = 0, TraceClock = 0, BindClock = 0;
    bool bOutside = true, bExposureInitialized = false;
};

