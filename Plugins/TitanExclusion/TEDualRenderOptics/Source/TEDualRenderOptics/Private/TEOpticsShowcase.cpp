#include "TEOpticsShowcase.h"
#include "TEScopeOpticComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

ATEOpticsShowcase::ATEOpticsShowcase()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Bench"));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ReviewEye"));
    Camera->SetupAttachment(RootComponent);
    Camera->FieldOfView = 90;
    Camera->bConstrainAspectRatio = false;
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
    Aperture = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Aperture"));
    Housing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Housing"));
    for (auto *Mesh : {Aperture.Get(), Housing.Get()})
    {
        Mesh->SetupAttachment(Camera);
        Mesh->SetRelativeLocation(FVector(32, 0, 0));
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
    }
    Optics = CreateDefaultSubobject<UTEScopeOpticComponent>(TEXT("Optics"));
    AutoPossessPlayer = EAutoReceiveInput::Player0;
}
void ATEOpticsShowcase::PawnClientRestart()
{
    Super::PawnClientRestart();
    Optics->BindLens(Aperture, 0, 10, Cast<APlayerController>(GetController()));
    Select(1);
    Aim();
}
void ATEOpticsShowcase::Select(int32 Index)
{
    if (Profiles.IsValidIndex(Index))
        Optics->SetOpticPreset(Profiles[Index]);
}
void ATEOpticsShowcase::One()
{
    Select(0);
}
void ATEOpticsShowcase::Four()
{
    Select(1);
}
void ATEOpticsShowcase::Eight()
{
    Select(2);
}
void ATEOpticsShowcase::Aim()
{
    Optics->SetADSAlpha(1);
}
void ATEOpticsShowcase::Hip()
{
    Optics->SetADSAlpha(0);
}
void ATEOpticsShowcase::Kick()
{
    Optics->InjectEyeboxOffset(FVector2D(.68, .1));
}
void ATEOpticsShowcase::Toggle()
{
    Optics->SetRenderMode(Optics->GetRenderMode() == ETEOpticRenderMode::TruePiP
                              ? ETEOpticRenderMode::SinglePassFallback
                              : ETEOpticRenderMode::TruePiP);
}
void ATEOpticsShowcase::SetupPlayerInputComponent(UInputComponent *Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::One, IE_Pressed, this, &ATEOpticsShowcase::One);
    Input->BindKey(EKeys::Two, IE_Pressed, this, &ATEOpticsShowcase::Four);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &ATEOpticsShowcase::Eight);
    Input->BindKey(EKeys::F, IE_Pressed, this, &ATEOpticsShowcase::Toggle);
    Input->BindKey(EKeys::Q, IE_Pressed, this, &ATEOpticsShowcase::Kick);
    Input->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ATEOpticsShowcase::Aim);
    Input->BindKey(EKeys::RightMouseButton, IE_Released, this, &ATEOpticsShowcase::Hip);
}
