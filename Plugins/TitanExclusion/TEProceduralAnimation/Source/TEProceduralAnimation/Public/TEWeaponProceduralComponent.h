#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TESpringDamper.h"
#include "TEWeaponProceduralComponent.generated.h"

class UTEWeaponProceduralDataAsset;
class UCameraComponent;
class APawn;

struct FTEProceduralInput
{
    // Centimetres per second in camera-yaw space; control rotation rate in degrees per second.
    FVector LocalVelocity = FVector::ZeroVector;
    FVector2D LookRate = FVector2D::ZeroVector; // X yaw, Y pitch
    bool bGrounded = true;
};

UCLASS(ClassGroup=(Animation), meta=(BlueprintSpawnableComponent))
class TEPROCEDURALANIMATION_API UTEWeaponProceduralComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UTEWeaponProceduralComponent();
    UPROPERTY(EditAnywhere, Category="Animation") TObjectPtr<UTEWeaponProceduralDataAsset> Preset;
    UPROPERTY(EditAnywhere, Category="Animation") FName OpticSocketName = TEXT("Socket_OpticAim");
    UPROPERTY(EditAnywhere, Category="Animation") int32 VariationSeed = 4759;
    UPROPERTY(EditAnywhere, Category="Animation") bool bApplyToWeaponRoot = true;

    // Delta in the original weapon root's axes. Compose Delta * RestWorld to get the final world pose.
    UPROPERTY(VisibleInstanceOnly, Transient, Category="Animation") FTransform FinalProceduralTransform;
    void BindViewRig(USceneComponent* WeaponRoot, UCameraComponent* Camera);
    void SetOpticSocketTransform(const FTransform& OpticRelativeToWeapon);
    void SetOpticSocketName(FName Name);
    void TriggerRecoilImpulse(float Strength = 1.f);
    void NotifyJumpOrLand(bool bLanding, float Strength = 1.f);
    void SetADSState(bool bAiming) { bWantsADS = bAiming; }
    double GetADSAlpha() const { return ADS.Position; }
    FRotator GetRecoilRotation() const { return RecoilRotation.Position; }
    FVector GetRecoilTranslation() const { return RecoilPosition.Position; }
    const UTEWeaponProceduralDataAsset& GetSettings() const;
    // Also usable by replay drivers with timestamped input segments.
    void AdvanceSimulation(double Dt, const FTEProceduralInput& Input);
    void UpdateRigPose(const FTransform& CameraWorld);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    APawn* ResolvePawn() const;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> RigRoot;
    UPROPERTY(Transient) TObjectPtr<UCameraComponent> RigCamera;
    FTransform RestRelative;
    TOptional<FTransform> OverrideSocket;
    TOptional<FRotator> LastLook;
    TOptional<bool> LastGrounded;
    FTESpringDamperRotator GaitRotation, RecoilRotation;
    FTESpringDamperVector GaitPosition, RecoilPosition;
    FTESpringDamperFloat Impact, ADS;
    FRandomStream Variation;
    double Remainder = 0, BreathPhase = 0, GaitPhase = 0, LastVerticalSpeed = 0;
    bool bWantsADS = false;
};
