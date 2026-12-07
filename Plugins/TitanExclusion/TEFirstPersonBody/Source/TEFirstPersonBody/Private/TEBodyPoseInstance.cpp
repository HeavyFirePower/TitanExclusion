#include "TEBodyPoseInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "AnimNodes/AnimNode_CopyPoseFromMesh.h"

namespace
{
struct FBodyCopyProxy : FAnimInstanceProxy
{
    FAnimNode_CopyPoseFromMesh Copy;
    FName HiddenRoot;
    explicit FBodyCopyProxy(UAnimInstance *Instance) : FAnimInstanceProxy(Instance)
    {
        Copy.bUseAttachedParent = false;
    }
    virtual void PreUpdate(UAnimInstance *Instance, float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, Dt);
        const auto *Body = CastChecked<UTEBodyPoseInstance>(Instance);
        Copy.SourceMeshComponent = Body->Source;
        auto *Lower = Instance->GetSkelMeshComponent();
        HiddenRoot = Lower && !Body->MaskRoot.IsNone() && Lower->IsBoneHiddenByName(Body->MaskRoot)
                         ? Body->MaskRoot
                         : NAME_None;
        Copy.PreUpdate(Instance);
    }
    virtual bool Evaluate(FPoseContext &Output) override
    {
        Copy.Evaluate_AnyThread(Output);
        if (!HiddenRoot.IsNone())
        {
            FBoneReference Bone(HiddenRoot);
            Bone.Initialize(Output.Pose.GetBoneContainer());
            const auto Index = Bone.GetCompactPoseIndex(Output.Pose.GetBoneContainer());
            if (Index.IsValid())
                Output.Pose[Index].SetScale3D(FVector::ZeroVector);
        }
        return true;
    }
};
} // namespace
FAnimInstanceProxy *UTEBodyPoseInstance::CreateAnimInstanceProxy()
{
    return new FBodyCopyProxy(this);
}
void UTEBodyPoseInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy *Proxy)
{
    delete static_cast<FBodyCopyProxy *>(Proxy);
}
