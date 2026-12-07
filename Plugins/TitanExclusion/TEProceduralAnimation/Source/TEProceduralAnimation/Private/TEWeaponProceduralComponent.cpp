#include "TEWeaponProceduralComponent.h"
#include "TEWeaponProceduralDataAsset.h"
#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

UTEWeaponProceduralComponent::UTEWeaponProceduralComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}
APawn* UTEWeaponProceduralComponent::ResolvePawn() const
{
    for (AActor* Actor = GetOwner(); Actor; Actor = Actor->GetOwner())
        if (APawn* Pawn = Cast<APawn>(Actor)) return Pawn;
    for (AActor* Actor = GetOwner(); Actor; Actor = Actor->GetAttachParentActor())
        if (APawn* Pawn = Cast<APawn>(Actor)) return Pawn;
    return GetOwner() ? GetOwner()->GetInstigator() : nullptr;
}
const UTEWeaponProceduralDataAsset& UTEWeaponProceduralComponent::GetSettings() const
{
    return Preset ? *Preset : *GetDefault<UTEWeaponProceduralDataAsset>();
}
void UTEWeaponProceduralComponent::BeginPlay()
{
    Super::BeginPlay();
    Variation.Initialize(VariationSeed);
    if (!RigRoot)
    {
        TInlineComponentArray<UMeshComponent*> Meshes(GetOwner());
        UMeshComponent* Candidate = nullptr;
        for (UMeshComponent* M : Meshes)
        {
            if (M->ComponentHasTag(TEXT("ProceduralWeaponRoot"))) { Candidate = M; break; }
            if (!Candidate && M->DoesSocketExist(OpticSocketName)) Candidate = M;
        }
        BindViewRig(Candidate,nullptr);
    }
}
void UTEWeaponProceduralComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    BindViewRig(nullptr,nullptr);
    Super::EndPlay(Reason);
}
void UTEWeaponProceduralComponent::BindViewRig(USceneComponent* Root, UCameraComponent* Camera)
{
    // A camera within the animated hierarchy would feed its own motion back into the next frame.
    if (Root && Camera && (Root == Camera || Camera->IsAttachedTo(Root))) return;
    if (Root != RigRoot)
    {
        if (IsValid(RigRoot) && bApplyToWeaponRoot) RigRoot->SetRelativeTransform(RestRelative);
        RigRoot = Root;
        RestRelative = Root ? Root->GetRelativeTransform() : FTransform::Identity;
    }
    RigCamera = Camera;
    LastLook.Reset();
}
void UTEWeaponProceduralComponent::SetOpticSocketName(FName Name)
{
    OpticSocketName = Name;
    OverrideSocket.Reset();
}
void UTEWeaponProceduralComponent::SetOpticSocketTransform(const FTransform& Relative)
{
    if (!Relative.IsValid()) return;
    OverrideSocket = Relative;
}
void UTEWeaponProceduralComponent::TriggerRecoilImpulse(float Strength)
{
    if (!FMath::IsFinite(Strength) || Strength <= 0) return;
    const auto& S = GetSettings();
    const double Side = Variation.FRandRange(-1.f,1.f);
    RecoilPosition.Velocity += S.KickPositionVelocity * double(Strength);
    RecoilRotation.Velocity += (S.KickRotationVelocity + FRotator(0, Side*S.HorizontalVariation, 0)) * double(Strength);
}
void UTEWeaponProceduralComponent::NotifyJumpOrLand(bool bLanding, float Strength)
{
    if (!FMath::IsFinite(Strength) || Strength <= 0) return;
    const auto& S = GetSettings();
    Impact.Velocity += (bLanding ? -S.LandingVelocity : S.JumpVelocity) * Strength;
}
void UTEWeaponProceduralComponent::AdvanceSimulation(double Dt, const FTEProceduralInput& Input)
{
    if (!FMath::IsFinite(Dt) || Dt<=0 || Input.LocalVelocity.ContainsNaN() || Input.LookRate.ContainsNaN()) return;
    const auto& S = GetSettings();
    const double Speed = Input.LocalVelocity.Size2D();
    const double Walk = FMath::Max(1.,S.WalkSpeed);
    const double Amount = Input.bGrounded ? FMath::Clamp(Speed/Walk,0.,1.) : 0.;
    const double Sprint = FMath::Clamp((Speed-Walk)/FMath::Max(1.,S.SprintSpeed-Walk),0.,1.);
    const double GaitHz = FMath::Lerp(S.WalkHz,S.SprintHz,Sprint)*Amount;
    const FVector Bob = FMath::Lerp(S.WalkPosition,S.SprintPosition,Sprint)*Amount;
    const FRotator Swing = FMath::Lerp(S.WalkRotation,S.SprintRotation,Sprint)*Amount;
    const double YawRate = FMath::Clamp(Input.LookRate.X,-720.,720.);
    const double PitchRate = FMath::Clamp(Input.LookRate.Y,-720.,720.);
    const double Strafe = FMath::Clamp(Input.LocalVelocity.Y/Walk,-1.,1.);
    const FRotator Lag(-PitchRate*S.LookLag,-YawRate*S.LookLag,-YawRate*S.LookRoll-Strafe*S.StrafeRoll);
    const FRichCurve* Curve = S.BreathingCurve.GetRichCurveConst();
    // The oscillator samples time-varying targets on one clock, independent of render frames.
    constexpr double H = 1./240.;
    Remainder += Dt;
    while (Remainder + 1.e-12 >= H)
    {
        Remainder -= H;
        BreathPhase = FMath::Fmod(BreathPhase+S.BreathHz*H,1.);
        GaitPhase = FMath::Fmod(GaitPhase+GaitHz*H,1.);
        const double B = Curve && Curve->GetNumKeys() ? Curve->Eval(BreathPhase) : FMath::Sin(UE_TWO_PI*BreathPhase);
        const double Side = FMath::Sin(UE_TWO_PI*GaitPhase), Lift = FMath::Sin(2.*UE_TWO_PI*GaitPhase);
        const FVector P = S.BreathPosition*B + Bob*FVector(Lift,Side,Lift);
        const FRotator R = S.BreathRotation*B + FRotator(Swing.Pitch*Lift,Swing.Yaw*Side,Swing.Roll*Side) + Lag;
        GaitPosition.Advance(P,S.MotionHz,S.MotionDamping,H);
        GaitRotation.Advance(R,S.MotionHz,S.MotionDamping,H);

    }

    // Integrate discrete event responses over their actual elapsed time, including sub-frame residuals.
    RecoilPosition.Advance(FVector::ZeroVector,S.RecoveryHz,S.RecoveryDamping,Dt);
    RecoilRotation.Advance(FRotator::ZeroRotator,S.RecoveryHz,S.RecoveryDamping,Dt);
    Impact.Advance(0,S.MotionHz,S.MotionDamping,Dt);
    const double Goal = bWantsADS ? 1. : 0.;
    ADS.Advance(Goal,S.ADSResponseHz,1.,Dt);
    if (FMath::Abs(ADS.Position-Goal)<1.e-7 && FMath::Abs(ADS.Velocity)<1.e-5) ADS = {Goal,0};
    if (!RigRoot)
        FinalProceduralTransform = FTransform(GaitRotation.Position+RecoilRotation.Position,
            GaitPosition.Position+RecoilPosition.Position+FVector(0,0,Impact.Position));
}
void UTEWeaponProceduralComponent::UpdateRigPose(const FTransform& CameraWorld)
{
    if (!IsValid(RigRoot) || !CameraWorld.IsValid()) return;
    USceneComponent* Parent = RigRoot->GetAttachParent();
    const FTransform Base = Parent ? RestRelative * Parent->GetSocketTransform(RigRoot->GetAttachSocketName()) : RestRelative;
    const FVector Offset = GaitPosition.Position+RecoilPosition.Position+FVector(0,0,Impact.Position);
    FTransform Pose = FTransform(GaitRotation.Position+RecoilRotation.Position,Offset)*Base;
    FTransform Socket;
    const bool HasSocket = OverrideSocket.IsSet() || RigRoot->DoesSocketExist(OpticSocketName);
    if (ADS.Position>0 && HasSocket)
    {
        Socket = OverrideSocket ? OverrideSocket.GetValue() : RigRoot->GetSocketTransform(OpticSocketName,RTS_Component);
        // Retain axial travel and roll at full ADS while keeping the socket centre and +X axis on the camera ray.
        const FVector Eye = CameraWorld.GetLocation() + CameraWorld.GetUnitAxis(EAxis::X) *
            FMath::Max(.01,GetSettings().EyeReliefCm+RecoilPosition.Position.X*.25);
        const FQuat DesiredSocket = CameraWorld.GetRotation()*FQuat(FVector::ForwardVector,FMath::DegreesToRadians(RecoilRotation.Position.Roll*.25));
        const FQuat Aim = (DesiredSocket*Socket.GetRotation().Inverse()).GetNormalized();
        const FVector RootLocation = Eye-Aim.RotateVector(Base.GetScale3D()*Socket.GetLocation());
        const FTransform Aligned(Aim,RootLocation,Base.GetScale3D());
        Pose.BlendWith(Aligned,FMath::Clamp(ADS.Position,0.,1.));
    }
    FinalProceduralTransform = Pose.GetRelativeTransform(Base);
    if (bApplyToWeaponRoot) RigRoot->SetWorldLocationAndRotation(Pose.GetLocation(),Pose.GetRotation());
}
void UTEWeaponProceduralComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    APawn* Pawn = ResolvePawn();
    FTransform Camera = RigCamera ? RigCamera->GetComponentTransform() : GetOwner()->GetActorTransform();
    if (!RigCamera)
    {
        const auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
        if (PC && PC->IsLocalController())
        {
            FVector Eye; FRotator Rot;
            PC->GetPlayerViewPoint(Eye,Rot);
            Camera = FTransform(Rot,Eye);
        }
        else
        {
            const AActor* Source = Pawn ? static_cast<const AActor*>(Pawn) : GetOwner();
            FVector Eye; FRotator Rot;
            Source->GetActorEyesViewPoint(Eye,Rot);
            Camera = FTransform(Rot,Eye);
            TInlineComponentArray<UCameraComponent*> Cameras(Source);
            for (const UCameraComponent* Candidate : Cameras)
                if (Candidate->IsActive() && (!RigRoot || !Candidate->IsAttachedTo(RigRoot)))
                {
                    Camera = Candidate->GetComponentTransform();
                    break;
                }
        }
    }
    const FRotator Look = Camera.Rotator();
    FTEProceduralInput Input;
    const FVector Velocity = Pawn ? Pawn->GetVelocity() : GetOwner()->GetVelocity();
    Input.LocalVelocity = FRotator(0,Look.Yaw,0).UnrotateVector(Velocity);
    if (LastLook && Dt>UE_SMALL_NUMBER)
    {
        const FRotator Delta = (Look-LastLook.GetValue()).GetNormalized();
        Input.LookRate = FVector2D(Delta.Yaw/Dt,Delta.Pitch/Dt);
    }
    LastLook = Look;
    if (const ACharacter* Character = Cast<ACharacter>(Pawn))
    {
        const auto* Move = Character->GetCharacterMovement();
        Input.bGrounded = Move->IsMovingOnGround();
        if (LastGrounded && *LastGrounded!=Input.bGrounded)
        {
            if (Input.bGrounded) NotifyJumpOrLand(true,FMath::Clamp(-LastVerticalSpeed/400.,.2,2.));
            else if (Move->IsFalling() && Velocity.Z>0) NotifyJumpOrLand(false);
        }
        LastGrounded = Input.bGrounded;
    }
    LastVerticalSpeed = Velocity.Z;
    AdvanceSimulation(Dt,Input);
    UpdateRigPose(Camera);
}
