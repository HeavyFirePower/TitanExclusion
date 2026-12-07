#include "TEWeaponModularityBench.h"
#include "TEWeaponModularComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Components/DirectionalLightComponent.h"

ATEWeaponModularityBench::ATEWeaponModularityBench()
{
    AutoPossessPlayer=EAutoReceiveInput::Player0;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("DisplayOrigin"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    // Native studio lights keep editor-only light icon textures out of the map.
    auto Light = [this](FName Name, FRotator Rotation, float Lux, FLinearColor Color, int32 Priority)
    {
        auto* C=CreateDefaultSubobject<UDirectionalLightComponent>(Name);
        C->SetupAttachment(RootComponent);
        C->SetMobility(EComponentMobility::Movable);
        C->SetRelativeRotation(Rotation);
        C->SetIntensity(Lux);
        C->SetLightColor(Color);
        C->ForwardShadingPriority=Priority;
        C->LightSourceAngle=7;
    };
    Light(TEXT("StudioKey"), FRotator(-48,55,0), 4.0f, FLinearColor(1,0.91f,0.78f), 2);
    Light(TEXT("StudioFill"), FRotator(-23,-120,0), .85f, FLinearColor(0.61f,0.8f,1), 1);
    Light(TEXT("StudioRim"), FRotator(-16,-48,0), 1.6f, FLinearColor(0.68f,0.86f,1), 0);
    Receiver=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Receiver"));
    Receiver->SetupAttachment(RootComponent);
    IronSight=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IronSight"));
    IronSight->SetupAttachment(Receiver,TEXT("Socket_IronMount"));
    for (auto* C : {Receiver.Get(),IronSight.Get()})
    {
        C->SetMobility(EComponentMobility::Movable);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    Assembly=CreateDefaultSubobject<UTEWeaponModularComponent>(TEXT("Assembly"));
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("ReviewCamera"));
    Camera->SetupAttachment(RootComponent);
    const FVector Eye(46,-120,39), Focus(6,0,0);
    Camera->SetRelativeLocation(Eye);
    Camera->SetRelativeRotation((Focus-Eye).Rotation());
    Camera->FieldOfView=35;
    Camera->bConstrainAspectRatio=false;
}
void ATEWeaponModularityBench::BeginPlay()
{
    Super::BeginPlay();
    Assembly->BindWeaponMesh(Receiver,IronSight);
}
bool ATEWeaponModularityBench::SelectBuild(int32 Index)
{
    if (Index==0) return Assembly->ClearAttachments();
    if (Index==1) return Assembly->ApplyBuildPreset(CQB);
    return Index==2 && Assembly->ApplyBuildPreset(DMR);
}
void ATEWeaponModularityBench::Bare(){ SelectBuild(0); }
void ATEWeaponModularityBench::Compact(){ SelectBuild(1); }
void ATEWeaponModularityBench::Precision(){ SelectBuild(2); }
void ATEWeaponModularityBench::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::One,IE_Pressed,this,&ATEWeaponModularityBench::Bare);
    Input->BindKey(EKeys::Two,IE_Pressed,this,&ATEWeaponModularityBench::Compact);
    Input->BindKey(EKeys::Three,IE_Pressed,this,&ATEWeaponModularityBench::Precision);
}
