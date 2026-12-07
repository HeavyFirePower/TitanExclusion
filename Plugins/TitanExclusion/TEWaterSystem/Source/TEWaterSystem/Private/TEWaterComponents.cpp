#include "TEWaterComponents.h"
#include "TEWaterBodyActor.h"
#include "TEWaterInteractionSubsystem.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

UTEWaterCameraComponent::UTEWaterCameraComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}
void UTEWaterCameraComponent::BeginPlay()
{
    Super::BeginPlay();
    Camera = GetOwner()->FindComponentByClass<UCameraComponent>();
    if (!UnderwaterMaterial)
        UnderwaterMaterial = LoadObject<UMaterialInterface>(
            nullptr, TEXT("/TEWaterSystem/Materials/M_PostProcess_Underwater_01.M_PostProcess_Underwater_01"));
    if (Camera && UnderwaterMaterial)
    {
        Lens = UMaterialInstanceDynamic::Create(UnderwaterMaterial, this);
        Camera->AddOrUpdateBlendable(Lens, 0);
    }
}
void UTEWaterCameraComponent::UpdateAt(FVector Eye, float Dt)
{
    auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>();
    auto *Body = S ? S->FindBody(Eye, 40) : nullptr;
    float Height = Eye.Z - 60;
    FVector Normal = FVector::UpVector;
    if (Body)
        Body->GetWaterSurfaceHeightAndNormalAt(Eye, Height, Normal);
    float Depth = Height - Eye.Z;
    bool Now = Body && (bSubmerged ? Depth > -.8f : Depth > .8f);
    if (Now != bSubmerged)
    {
        bSubmerged = Now;
        OnCameraSubmergedChanged.Broadcast(Now);
    }
    float Target = Body ? FMath::Clamp((Depth + 15.f) / 15.f, 0.f, 1.f) : 0.f;
    ImmersionBlend = FMath::Lerp(ImmersionBlend, Target, 1.f - FMath::Exp(-14.f * Dt));
    if (Lens && Camera)
    {
        Lens->SetScalarParameterValue(TEXT("SurfaceHeight"), Height);
        Lens->SetScalarParameterValue(TEXT("Immersion"), ImmersionBlend);
        Lens->SetScalarParameterValue(TEXT("CameraDepth"), FMath::Max(0.f, Depth));
        Camera->AddOrUpdateBlendable(Lens, ImmersionBlend > .001f ? 1.f : 0.f);
    }
}
void UTEWaterCameraComponent::TickComponent(float Dt, ELevelTick T, FActorComponentTickFunction *F)
{
    Super::TickComponent(Dt, T, F);
    if (Camera && Camera->IsActive())
        UpdateAt(Camera->GetComponentLocation(), Dt);
}
void UTEWaterCameraComponent::EndPlay(const EEndPlayReason::Type R)
{
    if (Camera && Lens)
        Camera->RemoveBlendable(Lens);
    Super::EndPlay(R);
}

UTEWaterBuoyancyComponent::UTEWaterBuoyancyComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    SamplePoints = {FVector(-50, -28, 0), FVector(-50, 28, 0), FVector(50, -28, 0), FVector(50, 28, 0)};
}
void UTEWaterBuoyancyComponent::TickComponent(float Dt, ELevelTick T, FActorComponentTickFunction *F)
{
    Super::TickComponent(Dt, T, F);
    auto *P = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent());
    auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>();
    ImmersedFraction = 0;
    if (!P || !S || SamplePoints.IsEmpty())
        return;
    const float Radius = FMath::Max(1.f, SampleRadius);
    const float Share = 1.f / SamplePoints.Num();
    for (FVector Local : SamplePoints)
    {
        FVector Pos = P->GetComponentTransform().TransformPosition(Local);
        auto *B = S->FindBody(Pos, Radius);
        if (!B)
            continue;
        float H;
        FVector N;
        B->GetWaterSurfaceHeightAndNormalAt(Pos, H, N);
        float t = FMath::Clamp(float((H - Pos.Z + Radius) / (2 * Radius)), 0.f, 1.f);
        float Fraction = t * t * (3 - 2 * t);
        ImmersedFraction += Share * Fraction;
        if (!P->IsSimulatingPhysics() || Fraction <= 0)
            continue;
        FVector Relative = FVector(B->FlowVelocity, 0) - P->GetPhysicsLinearVelocityAtPoint(Pos);
        FVector Force =
            FVector::UpVector * (WaterDensity * DisplacedVolumeM3 * FMath::Abs(GetWorld()->GetGravityZ())) +
            Relative * (P->GetMass() * Drag);
        P->AddForceAtLocation(Force * (Fraction * Share), Pos);
    }
}

UTEMovementWaterBridgeComponent::UTEMovementWaterBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}
void UTEMovementWaterBridgeComponent::BeginPlay()
{
    Super::BeginPlay();
    if (auto *C = Cast<ACharacter>(GetOwner()))
        Move = C->GetCharacterMovement();
    if (!Move)
    {
        SetComponentTickEnabled(false);
        return;
    }
    Move->AddTickPrerequisiteComponent(this);
    if (!Splash)
        Splash = LoadObject<UNiagaraSystem>(nullptr, TEXT("/TEWaterSystem/Niagara/NS_Water_Splash_01"));
    if (!Wake)
        Wake = LoadObject<UNiagaraSystem>(nullptr, TEXT("/TEWaterSystem/Niagara/NS_Water_Wake_01"));
    if (!Bubbles)
        Bubbles =
            LoadObject<UNiagaraSystem>(nullptr, TEXT("/TEWaterSystem/Niagara/NS_Water_UnderwaterBubbles_01"));
}
void UTEMovementWaterBridgeComponent::ReleaseSwimming()
{
    if (!OwnsSwimming || !Move || !Move->UpdatedComponent)
        return;
    Move->UpdatedComponent->SetPhysicsVolume(PreviousVolume.Get(), false);
    Move->UpdatedComponent->SetShouldUpdatePhysicsVolume(PreviousUpdate);
    if (PreviousUpdate)
        Move->UpdatedComponent->UpdatePhysicsVolume(false);
    Move->GetNavAgentPropertiesRef().bCanSwim = PreviousCanSwim;
    if (Move->MovementMode == MOVE_Swimming)
        Move->SetMovementMode(MOVE_Falling);
    OwnsSwimming = false;
    SwimmingBody.Reset();
}
void UTEMovementWaterBridgeComponent::TickComponent(float Dt, ELevelTick T, FActorComponentTickFunction *F)
{
    Super::TickComponent(Dt, T, F);
    if (!Move || !Move->UpdatedComponent)
        return;
    ACharacter *C = CastChecked<ACharacter>(GetOwner());
    auto *S = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>();
    if (!S)
        return;
    const double Half = C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector Feet = C->GetActorLocation() - FVector(0, 0, Half);
    auto *B = S->FindBody(Feet, 0);
    float H = Feet.Z;
    FVector N;
    if (B)
        B->GetWaterSurfaceHeightAndNormalAt(Feet, H, N);
    const float Fraction = (H - Feet.Z) / FMath::Max(1., 2 * Half);
    const float SwimAt = DepthState == ETEWaterDepth::Swimming ? .75f : .80f;
    const ETEWaterDepth Next = !B                   ? ETEWaterDepth::Dry
                               : Fraction >= SwimAt ? ETEWaterDepth::Swimming
                               : Fraction >= .52f   ? ETEWaterDepth::DeepWading
                                                    : ETEWaterDepth::ShallowWading;
    auto Emit = [&](UNiagaraSystem *FX, FVector At) {
        if (FX && GetWorld()->GetNetMode() != NM_DedicatedServer)
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, At, FRotator::ZeroRotator, FVector::OneVector,
                                                           true, true, ENCPoolMethod::AutoRelease);
    };
    FVector SurfacePoint(Feet.X, Feet.Y, H);
    if (Next != DepthState)
    {
        if (DepthState == ETEWaterDepth::Dry)
        {
            DryWalkSpeed = Move->MaxWalkSpeed;
            S->AddWaterRipple(SurfacePoint, 36, 3);
            Emit(Splash, SurfacePoint);
        }
        if (Next != ETEWaterDepth::Swimming)
            ReleaseSwimming();
        Move->MaxWalkSpeed = DryWalkSpeed * (Next == ETEWaterDepth::DeepWading      ? DeepSpeedFactor
                                             : Next == ETEWaterDepth::ShallowWading ? ShallowSpeedFactor
                                                                                    : 1.f);
        const bool WasStowed = DepthState >= ETEWaterDepth::DeepWading;
        DepthState = Next;
        OnWaterDepthChanged.Broadcast(Next);
        if (WasStowed != (Next >= ETEWaterDepth::DeepWading))
            OnStowWeaponChanged.Broadcast(Next >= ETEWaterDepth::DeepWading);
    }
    if (B && Next == ETEWaterDepth::Swimming)
    {
        if (!OwnsSwimming)
        {
            PreviousVolume = Move->UpdatedComponent->GetPhysicsVolume();
            PreviousUpdate = Move->UpdatedComponent->GetShouldUpdatePhysicsVolume();
            PreviousCanSwim = Move->GetNavAgentPropertiesRef().bCanSwim;
            OwnsSwimming = true;
        }
        Move->GetNavAgentPropertiesRef().bCanSwim = true;
        Move->UpdatedComponent->SetShouldUpdatePhysicsVolume(false);
        Move->UpdatedComponent->SetPhysicsVolume(B, false);
        SwimmingBody = B;
        if (Move->MovementMode != MOVE_Swimming)
            Move->SetMovementMode(MOVE_Swimming);
    }
    if (B && Move->Velocity.SizeSquared2D() > 225 && (WakeClock -= Dt) <= 0)
    {
        WakeClock = .22f;
        S->AddWaterRipple(SurfacePoint, 27, 1.4f);
        Emit(Wake, SurfacePoint);
    }
    FVector Eye;
    FRotator Rot;
    C->GetActorEyesViewPoint(Eye, Rot);
    const bool Dive = B && B->IsPointInWater(Eye);
    float NewOxygen = FMath::Clamp(Oxygen + Dt * (Dive ? -1.f / FMath::Max(1.f, BreathSeconds) : .16f), 0.f, 1.f);
    if (NewOxygen != Oxygen)
    {
        Oxygen = NewOxygen;
        OnOxygenChanged.Broadcast(Oxygen);
    }
    if (Dive && (BubbleClock -= Dt) <= 0)
    {
        BubbleClock = 1.65f;
        Emit(Bubbles, Eye);
    }
}
void UTEMovementWaterBridgeComponent::EndPlay(const EEndPlayReason::Type R)
{
    if (Move)
    {
        ReleaseSwimming();
        if (DepthState != ETEWaterDepth::Dry)
            Move->MaxWalkSpeed = DryWalkSpeed;
        Move->RemoveTickPrerequisiteComponent(this);
    }
    Super::EndPlay(R);
}
