#include "TEBodyShowcase.h"
#include "TEFirstPersonBodyComponent.h"
#include "TEFirstPersonBodyDataAsset.h"
#include "Animation/AnimInstanceProxy.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
namespace
{
struct FReviewPoseProxy : FAnimInstanceProxy
{
    float Stride = 0;
    explicit FReviewPoseProxy(UAnimInstance *Instance) : FAnimInstanceProxy(Instance)
    {
    }
    virtual void PreUpdate(UAnimInstance *Instance, float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance, Dt);
        Stride = CastChecked<UTEBodyReviewPose>(Instance)->Stride;
    }
    virtual bool Evaluate(FPoseContext &Output) override
    {
        Output.ResetToRefPose();
        for (const auto Name : {FName(TEXT("thigh_l")), FName(TEXT("thigh_r"))})
        {
            FBoneReference Bone(Name);
            Bone.Initialize(Output.Pose.GetBoneContainer());
            const auto Index = Bone.GetCompactPoseIndex(Output.Pose.GetBoneContainer());
            if (Index.IsValid())
            {
                auto &T = Output.Pose[Index];
                T.SetRotation((T.GetRotation() *
                               FQuat(FVector::YAxisVector, (Name == TEXT("thigh_l") ? 1. : -1.) * Stride * .22))
                                  .GetNormalized());
            }
        }
        return true;
    }
};
} // namespace
FAnimInstanceProxy *UTEBodyReviewPose::CreateAnimInstanceProxy()
{
    return new FReviewPoseProxy(this);
}
void UTEBodyReviewPose::DestroyAnimInstanceProxy(FAnimInstanceProxy *P)
{
    delete static_cast<FReviewPoseProxy *>(P);
}
ATEBodyShowcase::ATEBodyShowcase()
{
    auto *Root = CreateDefaultSubobject<USceneComponent>(TEXT("FeetOrigin"));
    SetRootComponent(Root);
    FullMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body3PMesh"));
    LegMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("LowerBody1PMesh"));
    ArmMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms1PMesh"));
    for (auto *M : {FullMesh.Get(), LegMesh.Get(), ArmMesh.Get()})
    {
        M->SetupAttachment(Root);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->ComponentTags.Add(M->GetFName());
        M->bEnableUpdateRateOptimizations = false;
    }
    FullMesh->SetAnimInstanceClass(UTEBodyReviewPose::StaticClass());
    Body = CreateDefaultSubobject<UTEFirstPersonBodyComponent>(TEXT("LayerController"));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ReviewCamera"));
    Camera->SetupAttachment(Root);
    Camera->SetRelativeLocation(FVector(13, 0, 166));
    Camera->SetRelativeRotation(FRotator(-85, 0, 0));
    Camera->FieldOfView = 105;
    Camera->bConstrainAspectRatio = true;
    Camera->AspectRatio = 16.f / 9.f;
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
    ArmMesh->SetupAttachment(Camera);
    ArmMesh->SetRelativeLocation(FVector(12, 0, -148));
    AutoPossessPlayer = EAutoReceiveInput::Player0;
    PrimaryActorTick.bCanEverTick = true;
}
void ATEBodyShowcase::BeginPlay()
{
    Super::BeginPlay();
    Body->Preset = Tactical;
    Body->BindMeshes(ArmMesh, LegMesh, FullMesh);
    SetReviewView(0);
}
void ATEBodyShowcase::SetReviewView(int Index)
{
    View = Index;
    if (View == 2)
        Body->SetIsLocallyControlled(false);
    else
        Body->UsePawnLocalControl();
    FVector Eye(13, 0, 166);
    FRotator Rot(-85, 0, 0);
    float Fov = 105;
    if (View == 1)
    {
        Eye = FVector(100, -155, 230);
        Rot = (FVector(108, 48, 0) - Eye).Rotation();
        Fov = 60;
    }
    if (View == 2)
    {
        Eye = FVector(219, -184, 214);
        Rot = (FVector(0, 0, 88) - Eye).Rotation();
        Fov = 62;
    }
    Camera->SetRelativeLocationAndRotation(Eye, Rot);
    Camera->SetFieldOfView(Fov);
}
void ATEBodyShowcase::Tick(float Dt)
{
    Super::Tick(Dt);
    if (auto *PC = Cast<APlayerController>(GetController()))
    {
        if (PC->WasInputKeyJustPressed(EKeys::One))
            SetReviewView(0);
        if (PC->WasInputKeyJustPressed(EKeys::Two))
            SetReviewView(1);
        if (PC->WasInputKeyJustPressed(EKeys::Three))
            SetReviewView(2);
        if (PC->WasInputKeyJustPressed(EKeys::H))
            Body->Preset = Body->Preset == Tactical ? Heavy : Tactical;
        if (PC->WasInputKeyJustPressed(EKeys::P))
            bAnimate = !bAnimate;
        if (PC->WasInputKeyJustPressed(EKeys::V))
            Body->SetShadowCastingEnabled(!FullMesh->CastShadow);
    }
    Phase += Dt * 3;
    if (auto *Pose = Cast<UTEBodyReviewPose>(FullMesh->GetAnimInstance()))
        Pose->Stride = bAnimate ? FMath::Sin(Phase) : 0;
}
ATEBodyShowcaseMode::ATEBodyShowcaseMode()
{
    DefaultPawnClass = nullptr;
}
