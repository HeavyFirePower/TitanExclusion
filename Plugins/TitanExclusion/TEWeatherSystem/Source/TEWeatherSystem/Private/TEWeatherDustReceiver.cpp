#include "TEWeatherDustReceiver.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

ATEWeatherDustReceiver::ATEWeatherDustReceiver()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.1f;
}
void ATEWeatherDustReceiver::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!EffectsCollection || !SurfaceMaterial) return;
    if (!IsValid(Surface) || Surface->Parent!=SurfaceMaterial)
    {
        Surface=UMaterialInstanceDynamic::Create(SurfaceMaterial,this);
        GetStaticMeshComponent()->SetMaterial(0,Surface);
    }
    float Amount=0;
    if (auto* Instance=GetWorld()->GetParameterCollectionInstance(EffectsCollection);
        Instance && Instance->GetScalarParameterValue(TEXT("Global_DustAmount"),Amount))
        Surface->SetScalarParameterValue(TEXT("Dust_Sensitivity"),Amount*Sensitivity);
}
