#include "TEFirstPersonReviewRig.h"
#include "TEFirstPersonViewComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"

ATEFirstPersonReviewRig::ATEFirstPersonReviewRig()
{
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FixedCamera"));
    SetRootComponent(Camera);
    Camera->FieldOfView = 105;
    Camera->bConstrainAspectRatio = true;
    Camera->AspectRatio = 16.f / 9.f;
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
    Gauge = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Viewmodel"));
    Gauge->SetupAttachment(Camera);
    Gauge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Gauge->SetCastShadow(false);
    Projection = CreateDefaultSubobject<UTEFirstPersonViewComponent>(TEXT("Projection"));
    AutoPossessPlayer = EAutoReceiveInput::Player0;
    PrimaryActorTick.bCanEverTick = true;
}
void ATEFirstPersonReviewRig::OnConstruction(const FTransform &T)
{
    Super::OnConstruction(T);
    if (!Gauge->GetStaticMesh())
        Gauge->SetStaticMesh(LoadObject<UStaticMesh>(
            nullptr, TEXT("/TEFirstPersonView/Geometry/SM_FirstPerson_Gauge_01.SM_FirstPerson_Gauge_01"), nullptr,
            LOAD_NoWarn));
    Projection->PrepareViewMesh(Gauge);
}
void ATEFirstPersonReviewRig::BeginPlay()
{
    Super::BeginPlay();
    SetSurfaceFinishes();
}
void ATEFirstPersonReviewRig::SetSurfaceFinishes()
{
    // The slots share the production presets. Only the demonstration dyes and sight illumination vary.
    static const FLinearColor Tints[] = {FLinearColor(.13f, .16f, .16f),    FLinearColor(.34f, .41f, .38f),
                                         FLinearColor(.47f, .20f, .105f),   FLinearColor(.083f, .104f, .069f),
                                         FLinearColor(.047f, .052f, .044f), FLinearColor(.22f, .72f, .66f),
                                         FLinearColor(.53f, .29f, .095f)};
    for (int32 Index = 0; Index < Gauge->GetNumMaterials() && Index < UE_ARRAY_COUNT(Tints); ++Index)
    {
        if (auto *MID = Gauge->CreateDynamicMaterialInstance(Index))
        {
            MID->SetScalarParameterValue(TEXT("Emissive_Color_Intensity"), Index == 5 ? 2.4f : 0.f);
            MID->SetVectorParameterValue(TEXT("Base_Tint"), Tints[Index]);
        }
    }
}
void ATEFirstPersonReviewRig::Tick(float Dt)
{
    Super::Tick(Dt);
    if (APlayerController *PC = Cast<APlayerController>(Controller); PC && PC->IsLocalController())
    {
        if (PC->WasInputKeyJustPressed(EKeys::P))
            Projection->bProjectionEnabled = !Projection->bProjectionEnabled;
        const bool Aiming = PC->IsInputKeyDown(EKeys::RightMouseButton);
        if (Aiming != bWasAiming)
            Projection->SetADSTransitionAlpha(Aiming ? 1 : 0, 10);
        bWasAiming = Aiming;
    }
}
ATEFirstPersonReviewMode::ATEFirstPersonReviewMode()
{
    DefaultPawnClass = nullptr;
}
