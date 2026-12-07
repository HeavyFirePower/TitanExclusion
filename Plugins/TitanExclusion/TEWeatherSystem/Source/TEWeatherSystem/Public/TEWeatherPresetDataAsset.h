#pragma once
#include "Engine/DataAsset.h"
#include "TEWeatherPresetDataAsset.generated.h"

USTRUCT(BlueprintType)
struct TEWEATHERSYSTEM_API FTEWeatherState
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="150000")) float SunLux = 65000.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="1700", ClampMax="15000")) float SunTemperature = 5600.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="8")) float SkyIntensity = 1.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1")) float CloudCoverage = 0.200f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="0.3")) float FogDensity = 0.008f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1")) float Global_Wetness = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="8")) float Global_WindStrength = 0.350f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="5")) float GustAmplitude = 0.080f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="4")) float GustFrequencyHz = 0.130f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1")) float Global_DustAmount = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1")) float LensRain = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1")) float LensDust = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="5000")) float RainSpawnRate = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1500")) float DustSpawnRate = 0.000f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather") FLinearColor FogColor = FLinearColor(.54f, .65f, .8f);
    static FTEWeatherState Interpolate(const FTEWeatherState& From, const FTEWeatherState& To, float Alpha);
};

UCLASS(BlueprintType)
class TEWEATHERSYSTEM_API UTEWeatherPresetDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather") FTEWeatherState Weather;
};
