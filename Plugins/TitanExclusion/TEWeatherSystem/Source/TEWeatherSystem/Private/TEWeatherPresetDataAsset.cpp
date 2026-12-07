#include "TEWeatherPresetDataAsset.h"

FTEWeatherState FTEWeatherState::Interpolate(const FTEWeatherState& From, const FTEWeatherState& To, float Alpha)
{
    FTEWeatherState Out;
    Out.SunLux = FMath::Lerp(From.SunLux, To.SunLux, Alpha);
    Out.SunTemperature = FMath::Lerp(From.SunTemperature, To.SunTemperature, Alpha);
    Out.SkyIntensity = FMath::Lerp(From.SkyIntensity, To.SkyIntensity, Alpha);
    Out.CloudCoverage = FMath::Lerp(From.CloudCoverage, To.CloudCoverage, Alpha);
    Out.FogDensity = FMath::Lerp(From.FogDensity, To.FogDensity, Alpha);
    Out.Global_Wetness = FMath::Lerp(From.Global_Wetness, To.Global_Wetness, Alpha);
    Out.Global_WindStrength = FMath::Lerp(From.Global_WindStrength, To.Global_WindStrength, Alpha);
    Out.GustAmplitude = FMath::Lerp(From.GustAmplitude, To.GustAmplitude, Alpha);
    Out.GustFrequencyHz = FMath::Lerp(From.GustFrequencyHz, To.GustFrequencyHz, Alpha);
    Out.Global_DustAmount = FMath::Lerp(From.Global_DustAmount, To.Global_DustAmount, Alpha);
    Out.LensRain = FMath::Lerp(From.LensRain, To.LensRain, Alpha);
    Out.LensDust = FMath::Lerp(From.LensDust, To.LensDust, Alpha);
    Out.RainSpawnRate = FMath::Lerp(From.RainSpawnRate, To.RainSpawnRate, Alpha);
    Out.DustSpawnRate = FMath::Lerp(From.DustSpawnRate, To.DustSpawnRate, Alpha);
    Out.FogColor = FMath::Lerp(From.FogColor, To.FogColor, Alpha);
    return Out;
}
