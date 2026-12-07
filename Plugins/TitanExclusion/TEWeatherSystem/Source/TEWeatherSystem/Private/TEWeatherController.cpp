#include "TEWeatherController.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#if WITH_EDITOR
#include "Editor.h"
#include "EditorViewportClient.h"
#endif

namespace
{
template<typename T> T* WeatherAsset(const TCHAR* Relative)
{
    return LoadObject<T>(nullptr, *(FString(TEXT("/TEWeatherSystem/")) + Relative), nullptr, LOAD_NoWarn);
}
void Scalar(UWorld* World, UMaterialParameterCollection* Collection, FName Key, float Value)
{
    if (Collection)
        if (auto* Instance = World->GetParameterCollectionInstance(Collection))
            Instance->SetScalarParameterValue(Key, Value);
}
}
ATEWeatherController::ATEWeatherController()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("WeatherOrigin"));
    Rain = CreateDefaultSubobject<UNiagaraComponent>(TEXT("LocalRain"));
    Dust = CreateDefaultSubobject<UNiagaraComponent>(TEXT("LocalDust"));
    for (auto* Component : { Rain.Get(), Dust.Get() })
    {
        Component->SetupAttachment(RootComponent);
        Component->SetAutoActivate(false);
        Component->SetAbsolute(false,true,true);
    }
}

void ATEWeatherController::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    if (!WeatherCollection) WeatherCollection=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/TEShaderLibrary/_Core/MPC_Weather.MPC_Weather"));
    if (!EffectsCollection) EffectsCollection=WeatherAsset<UMaterialParameterCollection>(TEXT("Materials/MPC_Weather_Effects_01"));
    if (!RainSystem) RainSystem=WeatherAsset<UNiagaraSystem>(TEXT("Niagara/NS_Weather_Rain_01"));
    if (!DustSystem) DustSystem=WeatherAsset<UNiagaraSystem>(TEXT("Niagara/NS_Weather_Dust_01"));
    if (!LensMaterial) LensMaterial=WeatherAsset<UMaterialInterface>(TEXT("Materials/M_PostProcess_WeatherLens_01"));
    if (!CloudMaterial) CloudMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
    if (StandardPresets.IsEmpty())
    {
        for (const TCHAR* Kind : {TEXT("Clear"),TEXT("Overcast"),TEXT("LightRain"),TEXT("Storm"),TEXT("DustStorm")})
            if (auto* Asset = WeatherAsset<UTEWeatherPresetDataAsset>(*FString::Printf(TEXT("Presets/DA_Weather_%s_01"),Kind))) StandardPresets.Add(Asset);
    }
    if (!Preset && StandardPresets.Num()) Preset=StandardPresets[0];
    if (Preset) CurrentWeather=From=To=Preset->Weather;
    Elapsed=DurationSeconds=0;
    if (GetWorld() && (GetWorld()->IsGameWorld() || bPreviewInEditor)) { BindEnvironment(); Apply(0); }
}
void ATEWeatherController::PostLoad()
{
    Super::PostLoad();
    if (Preset) CurrentWeather=From=To=Preset->Weather;
}
#if WITH_EDITOR
void ATEWeatherController::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    if (IsTemplate() || IsRunningCommandlet() || !GetWorld() || GetWorld()->WorldType!=EWorldType::Editor || PreviewTicker.IsValid()) return;
    PreviewTicker=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this](float Dt)
    {
        if (bPreviewInEditor && GEditor && !GEditor->PlayWorld && GetWorld()==GEditor->GetEditorWorldContext().World())
            Advance(Dt);
        return true;
    }));
}
void ATEWeatherController::PostUnregisterAllComponents()
{
    FTSTicker::RemoveTicker(PreviewTicker);
    PreviewTicker.Reset();
    Super::PostUnregisterAllComponents();
}
#endif
void ATEWeatherController::BeginPlay()
{
    Super::BeginPlay();
    BindEnvironment();
    if (Preset) TransitionToWeather(Preset,0);
}
void ATEWeatherController::TransitionToWeather(UTEWeatherPresetDataAsset* Target, float Duration)
{
    if (!Target) return;
    Preset=Target;
    From=CurrentWeather;
    To=Target->Weather;
    Elapsed=0;
    DurationSeconds=FMath::Max(0.f,Duration);
    if (DurationSeconds==0) { CurrentWeather=To; Apply(0); }
}
void ATEWeatherController::BindEnvironment()
{
    if (Sun.IsValid() && Sky.IsValid() && Clouds.IsValid() && Fog.IsValid() && Atmosphere.IsValid() && Post.IsValid()) return;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        AActor* Actor=*It;
        if (!Sun.IsValid()) Sun=Actor->FindComponentByClass<UDirectionalLightComponent>();
        if (!Sky.IsValid()) Sky=Actor->FindComponentByClass<USkyLightComponent>();
        if (!Atmosphere.IsValid()) Atmosphere=Actor->FindComponentByClass<USkyAtmosphereComponent>();
        if (!Clouds.IsValid()) Clouds=Actor->FindComponentByClass<UVolumetricCloudComponent>();
        if (!Fog.IsValid()) Fog=Actor->FindComponentByClass<UExponentialHeightFogComponent>();
        if (!Post.IsValid()) if (auto* Volume=Cast<APostProcessVolume>(Actor); Volume && Volume->bUnbound) Post=Volume;
    }
}
bool ATEWeatherController::GetCameraPosition(FVector& Position) const
{
    if (GetWorld()->IsGameWorld())
    {
        if (auto* PC=GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
        { Position=PC->PlayerCameraManager->GetCameraLocation(); return true; }
    }
#if WITH_EDITOR
    else if (GEditor)
    {
        for (auto* Client : GEditor->GetAllViewportClients())
            if (Client && Client->GetWorld()==GetWorld() && Client->IsPerspective() && Client->Viewport && Client->Viewport==GEditor->GetActiveViewport())
            { Position=Client->GetViewLocation(); return true; }
        for (auto* Client : GEditor->GetAllViewportClients())
            if (Client && Client->GetWorld()==GetWorld() && Client->IsPerspective())
            { Position=Client->GetViewLocation(); return true; }
    }
#endif
    return false;
}
void ATEWeatherController::Tick(float Dt)
{
    Super::Tick(Dt);
    if (GetWorld()->IsGameWorld()) Advance(Dt);
}
void ATEWeatherController::Advance(float Dt)
{
    if ((BindClock-=Dt)<=0) { BindEnvironment(); BindClock=2.f; }
    if (Elapsed<DurationSeconds)
    {
        Elapsed=FMath::Min(Elapsed+Dt,DurationSeconds);
        CurrentWeather=FTEWeatherState::Interpolate(From,To,FMath::SmoothStep(0.f,1.f,Elapsed/DurationSeconds));
    }
    if (DayLengthMinutes>0) TimeOfDay=FMath::Fmod(TimeOfDay+Dt*24.f/(DayLengthMinutes*60.f),24.f);
    Apply(Dt);
}
void ATEWeatherController::ApplyParticles(UNiagaraComponent* Component, UNiagaraSystem* System, float Rate, const FVector& Velocity, const FVector& Camera)
{
    if (Component->GetAsset()!=System) Component->SetAsset(System);
    if (!System) return;
    Component->SetWorldLocation(Camera);
    Component->SetVariableFloat(TEXT("User.SpawnRate"),Rate);
    Component->SetVariableVec3(TEXT("User.Velocity"),Velocity);
    Component->SetVisibility(OutdoorExposure>.015f);
    if ((Rate>.1f) != Component->IsActive())
    {
        if (Rate>.1f) Component->Activate(); else Component->DeactivateImmediate();
    }
}
void ATEWeatherController::Apply(float Dt)
{
    UWorld* World=GetWorld();
    if (!World || GetNetMode()==NM_DedicatedServer) return;
    const auto& S=CurrentWeather;
    const float Phase=(TimeOfDay-6.f)*PI/12.f;
    const float Elevation=FMath::Sin(Phase);
    if (Sun.IsValid())
    {
        const float Azimuth=FMath::DegreesToRadians(SunAzimuth);
        const FVector Direction(-FMath::Cos(Phase)*FMath::Cos(Azimuth),-FMath::Cos(Phase)*FMath::Sin(Azimuth),-Elevation);
        Sun->SetWorldRotation(Direction.Rotation()); Sun->SetUseTemperature(true); Sun->SetTemperature(S.SunTemperature);
        Sun->SetAtmosphereSunLight(true); Sun->SetIntensity(S.SunLux*FMath::SmoothStep(-.06f,.2f,Elevation));
    }
    if (Sky.IsValid()) Sky->SetIntensity(S.SkyIntensity);
    if (Atmosphere.IsValid()) Atmosphere->SetMieScatteringScale(.004f+.035f*S.Global_DustAmount);
    if (Fog.IsValid())
    {
        Fog->SetFogDensity(S.FogDensity); Fog->SetFogInscatteringColor(S.FogColor);
        Fog->SetSkyAtmosphereAmbientContributionColorScale(S.FogColor);
    }
    if (Clouds.IsValid() && CloudMaterial)
    {
        if (!CloudInstance || CloudInstance->Parent != CloudMaterial)
            CloudInstance = UMaterialInstanceDynamic::Create(CloudMaterial, this);
        if (Clouds->GetMaterial() != CloudInstance) Clouds->SetMaterial(CloudInstance);
        CloudInstance->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), FMath::Lerp(-1.1f, .85f, S.CloudCoverage));
        CloudInstance->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"), FMath::Lerp(.005f, .017f, S.CloudCoverage));
    }
    GustPhase=FMath::Fmod(GustPhase+Dt*S.GustFrequencyHz*2.f*PI,2.f*PI);
    const float Wind=FMath::Max(0.f,S.Global_WindStrength+S.GustAmplitude*FMath::Sin(GustPhase));
    Scalar(World,WeatherCollection,TEXT("Global_RainWetness"),S.Global_Wetness);
    Scalar(World,WeatherCollection,TEXT("Global_WindStrength"),Wind);
    Scalar(World,EffectsCollection,TEXT("Global_DustAmount"),S.Global_DustAmount);
    Scalar(World,EffectsCollection,TEXT("CloudCoverage"),S.CloudCoverage);
    FVector Camera;
    if (!GetCameraPosition(Camera)) return;
    if ((TraceClock-=Dt)<=0 || !bExposureInitialized)
    {
        FCollisionQueryParams Params(SCENE_QUERY_STAT(WeatherShelter),false,this);
        if (auto* PC=World->GetFirstPlayerController()) Params.AddIgnoredActor(PC->GetPawn());
        bOutside=!World->LineTraceTestByChannel(Camera,Camera+FVector(0,0,RoofTraceHeight),RoofTraceChannel,Params);
        TraceClock=.12f;
    }
    const float Target=bOutside?1.f:0.f;
    OutdoorExposure=bExposureInitialized ? FMath::Lerp(OutdoorExposure,Target,1.f-FMath::Exp(-5.f*Dt)) : Target;
    bExposureInitialized=true;
    Scalar(World,EffectsCollection,TEXT("LensRain"),S.LensRain*OutdoorExposure);
    Scalar(World,EffectsCollection,TEXT("LensDust"),S.LensDust*OutdoorExposure);
    if (Post.IsValid() && LensMaterial)
        Post->AddOrUpdateBlendable(LensMaterial,FMath::Clamp(FMath::Max(S.LensRain,S.LensDust)*OutdoorExposure,0.f,1.f));
    ApplyParticles(Rain,RainSystem,FMath::Clamp(S.RainSpawnRate,0.f,5000.f)*OutdoorExposure,FVector(160*Wind,80*Wind,-1250),Camera);
    ApplyParticles(Dust,DustSystem,FMath::Clamp(S.DustSpawnRate,0.f,1500.f)*OutdoorExposure,FVector(100+105*Wind,35*Wind,-12),Camera);
}

