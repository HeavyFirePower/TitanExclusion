#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TEBodyPoseInstance.generated.h"

UCLASS(Transient)
class TEFIRSTPERSONBODY_API UTEBodyPoseInstance : public UAnimInstance
{
    GENERATED_BODY()
  public:
    TWeakObjectPtr<USkeletalMeshComponent> Source;
    FName MaskRoot;

  protected:
    virtual FAnimInstanceProxy *CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy) override;
};
