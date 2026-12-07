#include "TEProceduralShowcase.h"
#include "TEWeaponProceduralComponent.h"
#include "TEWeaponProceduralDataAsset.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

ATEProceduralShowcase::ATEProceduralShowcase()
{
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("ReviewCamera"));
    SetRootComponent(Camera);
    Camera->FieldOfView = 70;
    ReferenceBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ReferenceBody"));
    ReferenceBody->SetupAttachment(Camera);
    ReferenceBody->SetRelativeLocation(FVector(29,8,-7));
    ReferenceBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ReferenceBody->ComponentTags.Add(TEXT("ProceduralWeaponRoot"));
    Aperture = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OpticAperture"));
    Aperture->SetupAttachment(ReferenceBody,TEXT("Socket_OpticAim"));
    Aperture->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    OpticRiser = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OpticMount"));
    OpticRiser->SetupAttachment(ReferenceBody);
    OpticRiser->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Animation = CreateDefaultSubobject<UTEWeaponProceduralComponent>(TEXT("ProceduralAnimation"));
    AutoPossessPlayer = EAutoReceiveInput::Player0;
    PrimaryActorTick.bCanEverTick = true;
}
void ATEProceduralShowcase::BeginPlay()
{
    Super::BeginPlay();
    Animation->AddTickPrerequisiteActor(this);
    Animation->BindViewRig(ReferenceBody,Camera);
    SelectProfile(0);
    SelectOptic(false);
}
void ATEProceduralShowcase::SelectOptic(bool High)
{
    bHigh=High;
    const FName Name = High ? TEXT("Socket_OpticAimHigh") : TEXT("Socket_OpticAim");
    Animation->SetOpticSocketName(Name);
    if (ReferenceBody->DoesSocketExist(Name))
    {
        const FTransform Socket = ReferenceBody->GetSocketTransform(Name,RTS_Component);
        const FVector Top = Socket.TransformPosition(FVector(0,0,-2.4));
        const FVector Base(Top.X,Top.Y,1.75);
        const FVector Link = Top-Base;
        OpticRiser->SetRelativeLocationAndRotation((Top+Base)*.5,FRotationMatrix::MakeFromZ(Link.GetSafeNormal()).ToQuat());
        OpticRiser->SetRelativeScale3D(FVector(1,1,Link.Size()));
    }
    Aperture->AttachToComponent(ReferenceBody,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Name);
}
void ATEProceduralShowcase::SelectProfile(int32 Index)
{
    if (Profiles.IsValidIndex(Index)) Animation->Preset = Profiles[Index];
}
void ATEProceduralShowcase::Tick(float Dt)
{
    Super::Tick(Dt);
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) return;
    const auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
    const auto Pressed = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
    if (Pressed(EKeys::Q)) SelectOptic(!bHigh);
    if (Pressed(EKeys::One)) SelectProfile(0);
    if (Pressed(EKeys::Two)) SelectProfile(1);
    if (Pressed(EKeys::Three)) SelectProfile(2);
    Animation->SetADSState(Down(EKeys::RightMouseButton));
    if (Down(EKeys::LeftMouseButton))
    {
        ShotClock -= Dt;
        while (ShotClock <= 0) { Animation->TriggerRecoilImpulse(); ShotClock += .1; }
    }
    else ShotClock=0;
    if (Pressed(EKeys::SpaceBar) && JumpTime<0)
    {
        JumpTime=0;
        Animation->NotifyJumpOrLand(false);
    }
    if (JumpTime>=0 && (JumpTime+=Dt)>=.45) { Animation->NotifyJumpOrLand(true); JumpTime=-1; }
    float Yaw, Pitch;
    PC->GetInputMouseDelta(Yaw,Pitch);
    FRotator R = GetActorRotation();
    R.Yaw += Yaw*.15;
    R.Pitch = FMath::Clamp(R.Pitch-Pitch*.15,-65.,65.);
    SetActorRotation(R);
    const FVector Input(double(Down(EKeys::W))-Down(EKeys::S),double(Down(EKeys::D))-Down(EKeys::A),0);
    const auto& S = Animation->GetSettings();
    DemoVelocity = FRotator(0,R.Yaw,0).RotateVector(Input.GetClampedToMaxSize(1.))*(Down(EKeys::LeftShift) ? S.SprintSpeed : S.WalkSpeed);
    AddActorWorldOffset(DemoVelocity*Dt);
}
ATEProceduralShowcaseMode::ATEProceduralShowcaseMode() { DefaultPawnClass = nullptr; }
