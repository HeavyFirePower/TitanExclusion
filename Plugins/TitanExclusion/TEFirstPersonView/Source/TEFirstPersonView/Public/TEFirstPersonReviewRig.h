#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "TEFirstPersonReviewRig.generated.h"
class UCameraComponent;
class UStaticMeshComponent;
class UTEFirstPersonViewComponent;

UCLASS()
class TEFIRSTPERSONVIEW_API ATEFirstPersonReviewRig : public APawn
{
    GENERATED_BODY()
  public:
    ATEFirstPersonReviewRig();
    UPROPERTY(VisibleAnywhere, Category = "Review")
    TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, Category = "Review")
    TObjectPtr<UStaticMeshComponent> Gauge;
    UPROPERTY(VisibleAnywhere, Category = "Review")
    TObjectPtr<UTEFirstPersonViewComponent> Projection;
    void Tick(float Dt) override;
    void OnConstruction(const FTransform &Transform) override;
    void BeginPlay() override;

  private:
    bool bWasAiming = false;
    void SetSurfaceFinishes();
};
UCLASS()
class TEFIRSTPERSONVIEW_API ATEFirstPersonReviewMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    ATEFirstPersonReviewMode();
};
