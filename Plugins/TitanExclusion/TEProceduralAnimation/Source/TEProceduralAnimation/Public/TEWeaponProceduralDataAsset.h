#pragma once
#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "TEWeaponProceduralDataAsset.generated.h"

UCLASS()
class TEPROCEDURALANIMATION_API UTEWeaponProceduralDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UTEWeaponProceduralDataAsset();
    // Local curve input is one complete breath [0,1]. An empty curve falls back to a sine.
    UPROPERTY(EditAnywhere, Category="Idle") FRuntimeFloatCurve BreathingCurve;
    UPROPERTY(EditAnywhere, Category="Idle", meta=(ClampMin="0")) double BreathHz = .28;
    UPROPERTY(EditAnywhere, Category="Idle") FVector BreathPosition = FVector(.16,.08,.26);
    UPROPERTY(EditAnywhere, Category="Idle") FRotator BreathRotation = FRotator(.32,.14,.10);
    UPROPERTY(EditAnywhere, Category="Gait", meta=(ClampMin="1")) double WalkSpeed = 250;
    UPROPERTY(EditAnywhere, Category="Gait", meta=(ClampMin="1")) double SprintSpeed = 560;
    UPROPERTY(EditAnywhere, Category="Gait", meta=(ClampMin="0")) double WalkHz = 1.65;
    UPROPERTY(EditAnywhere, Category="Gait", meta=(ClampMin="0")) double SprintHz = 2.55;
    UPROPERTY(EditAnywhere, Category="Gait") FVector WalkPosition = FVector(.48,.72,.55);
    UPROPERTY(EditAnywhere, Category="Gait") FVector SprintPosition = FVector(.85,1.35,1.1);
    UPROPERTY(EditAnywhere, Category="Gait") FRotator WalkRotation = FRotator(.5,.42,.65);
    UPROPERTY(EditAnywhere, Category="Gait") FRotator SprintRotation = FRotator(1.4,.9,1.3);
    UPROPERTY(EditAnywhere, Category="Sway") double LookLag = .016;
    UPROPERTY(EditAnywhere, Category="Sway") double LookRoll = .014;
    UPROPERTY(EditAnywhere, Category="Sway") double StrafeRoll = 3.2;
    UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin=".1")) double MotionHz = 4.5;
    UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="0")) double MotionDamping = .92;
    UPROPERTY(EditAnywhere, Category="Impact") double JumpVelocity = 6.0;
    UPROPERTY(EditAnywhere, Category="Impact") double LandingVelocity = 22.0;
    UPROPERTY(EditAnywhere, Category="Recoil") FVector KickPositionVelocity = FVector(-50,1,3);
    UPROPERTY(EditAnywhere, Category="Recoil") FRotator KickRotationVelocity = FRotator(68,0,7);
    UPROPERTY(EditAnywhere, Category="Recoil", meta=(ClampMin="0")) double HorizontalVariation = 9;
    UPROPERTY(EditAnywhere, Category="Recoil", meta=(ClampMin=".1")) double RecoveryHz = 2.8;
    UPROPERTY(EditAnywhere, Category="Recoil", meta=(ClampMin="0")) double RecoveryDamping = .79;
    UPROPERTY(EditAnywhere, Category="ADS", meta=(ClampMin=".1")) double ADSResponseHz = 4.0;
    UPROPERTY(EditAnywhere, Category="ADS", meta=(ClampMin=".01")) double EyeReliefCm = 25;
};
