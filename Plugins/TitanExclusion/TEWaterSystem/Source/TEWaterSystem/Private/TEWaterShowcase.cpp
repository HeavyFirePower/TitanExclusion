#include "TEWaterShowcase.h"
#include "TEWaterComponents.h"
#include "TEWaterInteractionSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"

ATEWaterShowcaseCharacter::ATEWaterShowcaseCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    auto *Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Cam->SetupAttachment(GetCapsuleComponent());
    Cam->SetRelativeLocation(FVector(0, 0, 62));
    Cam->bUsePawnControlRotation = true;
    CreateDefaultSubobject<UTEWaterCameraComponent>(TEXT("WaterCamera"));
    CreateDefaultSubobject<UTEMovementWaterBridgeComponent>(TEXT("WaterMovement"));
}
void ATEWaterShowcaseCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    auto *PC = Cast<APlayerController>(Controller);
    if (!PC || !PC->IsLocalController())
        return;
    float DX, DY;
    PC->GetInputMouseDelta(DX, DY);
    AddControllerYawInput(DX * .65f);
    AddControllerPitchInput(-DY * .65f);
    FRotator R = PC->GetControlRotation();
    if (!GetCharacterMovement()->IsSwimming())
        R.Pitch = 0;
    AddMovementInput(R.Vector(), int32(PC->IsInputKeyDown(EKeys::W)) - int32(PC->IsInputKeyDown(EKeys::S)));
    AddMovementInput(FRotationMatrix(R).GetUnitAxis(EAxis::Y),
                     int32(PC->IsInputKeyDown(EKeys::D)) - int32(PC->IsInputKeyDown(EKeys::A)));
    if (GetCharacterMovement()->IsSwimming())
        AddMovementInput(FVector::UpVector, int32(PC->IsInputKeyDown(EKeys::SpaceBar)) -
                                                int32(PC->IsInputKeyDown(EKeys::LeftControl)));
    if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        FVector Eye;
        FRotator View;
        PC->GetPlayerViewPoint(Eye, View);
        FHitResult Hit;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(WaterPointer), false, this);
        if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 15000, ECC_Visibility, Q))
            if (auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>();
                S && S->FindBody(Hit.ImpactPoint, 12))
                S->AddWaterRipple(Hit.ImpactPoint, 22, 10);
    }
}
ATEWaterShowcaseMode::ATEWaterShowcaseMode()
{
    DefaultPawnClass = ATEWaterShowcaseCharacter::StaticClass();
}
ATEWaterReviewCamera::ATEWaterReviewCamera()
{
    CreateDefaultSubobject<UTEWaterCameraComponent>(TEXT("WaterCamera"));
}
ATEWaterFloat::ATEWaterFloat()
{
    CreateDefaultSubobject<UTEWaterBuoyancyComponent>(TEXT("WaterBuoyancy"));
}
