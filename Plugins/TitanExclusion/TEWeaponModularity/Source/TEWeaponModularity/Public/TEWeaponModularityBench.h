#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TEWeaponModularityBench.generated.h"

class UStaticMeshComponent;
class UTEWeaponModularComponent;
class UTEWeaponBuildPresetDataAsset;
class UCameraComponent;

UCLASS()
class TEWEAPONMODULARITY_API ATEWeaponModularityBench : public APawn
{
    GENERATED_BODY()
public:
    ATEWeaponModularityBench();
    UPROPERTY(VisibleAnywhere, Category="Bench") TObjectPtr<UStaticMeshComponent> Receiver;
    UPROPERTY(VisibleAnywhere, Category="Bench") TObjectPtr<UStaticMeshComponent> IronSight;
    UPROPERTY(VisibleAnywhere, Category="Bench") TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, Category="Bench") TObjectPtr<UTEWeaponModularComponent> Assembly;
    UPROPERTY(EditInstanceOnly, Category="Builds") TObjectPtr<UTEWeaponBuildPresetDataAsset> CQB;
    UPROPERTY(EditInstanceOnly, Category="Builds") TObjectPtr<UTEWeaponBuildPresetDataAsset> DMR;
    UFUNCTION() bool SelectBuild(int32 Index);
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void BeginPlay() override;
private:
    void Bare(); void Compact(); void Precision();
};
