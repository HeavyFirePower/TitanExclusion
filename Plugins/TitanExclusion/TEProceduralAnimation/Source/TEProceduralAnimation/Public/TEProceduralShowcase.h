#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "TEProceduralShowcase.generated.h"

class UTEWeaponProceduralComponent;
class UTEWeaponProceduralDataAsset;
class UCameraComponent;
class UStaticMeshComponent;
UCLASS()
class TEPROCEDURALANIMATION_API ATEProceduralShowcase : public APawn
{
    GENERATED_BODY()
public:
    ATEProceduralShowcase();
    UPROPERTY(VisibleAnywhere, Category="Review") TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, Category="Review") TObjectPtr<UStaticMeshComponent> ReferenceBody;
    UPROPERTY(VisibleAnywhere, Category="Review") TObjectPtr<UStaticMeshComponent> Aperture;
    UPROPERTY(VisibleAnywhere, Category="Review") TObjectPtr<UStaticMeshComponent> OpticRiser;
    UPROPERTY(VisibleAnywhere, Category="Review") TObjectPtr<UTEWeaponProceduralComponent> Animation;
    UPROPERTY(EditAnywhere, Category="Review") TArray<TObjectPtr<UTEWeaponProceduralDataAsset>> Profiles;
    void SelectOptic(bool High);
    void SelectProfile(int32 Index);
    virtual FVector GetVelocity() const override { return DemoVelocity; }
    virtual void Tick(float Dt) override;
protected:
    virtual void BeginPlay() override;
private:
    FVector DemoVelocity = FVector::ZeroVector;
    bool bHigh = false;
    double ShotClock = 0, JumpTime = -1;
};
UCLASS()
class TEPROCEDURALANIMATION_API ATEProceduralShowcaseMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ATEProceduralShowcaseMode();
};
