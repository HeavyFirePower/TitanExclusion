#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "Animation/AnimInstance.h"
#include "TEBodyShowcase.generated.h"
class UCameraComponent;
class UTEFirstPersonBodyComponent;
class UTEFirstPersonBodyDataAsset;

UCLASS(Transient)
class TEFIRSTPERSONBODY_API UTEBodyReviewPose : public UAnimInstance
{
    GENERATED_BODY()
  public:
    float Stride = 0;
    virtual FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
};
UCLASS()
class TEFIRSTPERSONBODY_API ATEBodyShowcase : public APawn
{
    GENERATED_BODY()
  public:
    ATEBodyShowcase();
    UPROPERTY(VisibleAnywhere, Category = "Review") TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, Category = "Review") TObjectPtr<USkeletalMeshComponent> FullMesh;
    UPROPERTY(VisibleAnywhere, Category = "Review") TObjectPtr<USkeletalMeshComponent> LegMesh;
    UPROPERTY(VisibleAnywhere, Category = "Review") TObjectPtr<USkeletalMeshComponent> ArmMesh;
    UPROPERTY(VisibleAnywhere, Category = "Review") TObjectPtr<UTEFirstPersonBodyComponent> Body;
    UPROPERTY(EditAnywhere, Category = "Review") TObjectPtr<UTEFirstPersonBodyDataAsset> Tactical;
    UPROPERTY(EditAnywhere, Category = "Review") TObjectPtr<UTEFirstPersonBodyDataAsset> Heavy;
    void SetReviewView(int Index);
    virtual void Tick(float Dt) override;

  protected:
    virtual void BeginPlay() override;

  private:
    double Phase = 0;
    bool bAnimate = false;
    int View = 0;
};
UCLASS()
class TEFIRSTPERSONBODY_API ATEBodyShowcaseMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    ATEBodyShowcaseMode();
};
