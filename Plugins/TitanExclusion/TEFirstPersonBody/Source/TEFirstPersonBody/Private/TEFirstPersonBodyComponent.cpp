#include "TEFirstPersonBodyComponent.h"
#include "TEFirstPersonBodyDataAsset.h"
#include "TEBodyPoseInstance.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"

UTEFirstPersonBodyComponent::UTEFirstPersonBodyComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}
const UTEFirstPersonBodyDataAsset &UTEFirstPersonBodyComponent::Settings() const
{
    return Preset ? *Preset : *GetDefault<UTEFirstPersonBodyDataAsset>();
}
bool UTEFirstPersonBodyComponent::IsLocalView() const
{
    if (LocalOverride.IsSet())
        return LocalOverride.GetValue();
    const APawn *Pawn = Cast<APawn>(GetOwner());
    return Pawn && Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled();
}
void UTEFirstPersonBodyComponent::BeginPlay()
{
    Super::BeginPlay();
    if (Body3PMesh)
        return;
    USkeletalMeshComponent *Arms = nullptr, *Lower = nullptr, *Full = nullptr;
    TInlineComponentArray<USkeletalMeshComponent *> Meshes(GetOwner());
    for (auto *Mesh : Meshes)
    {
        if (Mesh->ComponentHasTag(TEXT("Arms1PMesh")))
            Arms = Mesh;
        if (Mesh->ComponentHasTag(TEXT("LowerBody1PMesh")))
            Lower = Mesh;
        if (Mesh->ComponentHasTag(TEXT("Body3PMesh")))
            Full = Mesh;
    }
    if (Arms && Lower && Full)
        BindMeshes(Arms, Lower, Full);
}
bool UTEFirstPersonBodyComponent::BindMeshes(USkeletalMeshComponent *Arms, USkeletalMeshComponent *Lower,
                                             USkeletalMeshComponent *Full)
{
    if (!IsValid(Arms) || !IsValid(Lower) || !IsValid(Full) || Arms == Lower || Lower == Full || Full == Arms ||
        Arms->GetWorld() != GetWorld() || Lower->GetWorld() != GetWorld() || Full->GetWorld() != GetWorld() ||
        Full->IsAttachedTo(Lower))
        return false;
    if (Arms == Arms1PMesh && Lower == LowerBody1PMesh && Full == Body3PMesh)
    {
        SyncPoseMask();
        SyncLayers();
        return true;
    }
    UnbindMeshes();
    Arms1PMesh = Arms;
    LowerBody1PMesh = Lower;
    Body3PMesh = Full;
    RestLower = Lower->GetRelativeLocation();
    SavedTick = Full->VisibilityBasedAnimTickOption;
    Full->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    SavedMode = Lower->GetAnimationMode();
    SavedClass = Lower->GetAnimClass();
    SavedAnimation = Lower->AnimationData;
    if (auto *Playback = Lower->GetSingleNodeInstance())
        SavedAnimation.PopulateFrom(Playback);
    SavedLeader = Lower->LeaderPoseComponent;
    Lower->SetLeaderPoseComponent(nullptr);
    Lower->AddTickPrerequisiteComponent(Full);
    Lower->SetAnimInstanceClass(UTEBodyPoseInstance::StaticClass());
    SyncPoseMask();
    SyncLayers();
    return true;
}
void UTEFirstPersonBodyComponent::RestoreSections()
{
    if (IsValid(LowerBody1PMesh) && LowerBody1PMesh->GetSkeletalMeshAsset() == SectionMesh.Get())
        for (const FIntVector &S : HiddenSections)
            LowerBody1PMesh->ShowMaterialSection(S.X, S.Y, true, S.Z);
    HiddenSections.Reset();
    LastSectionNames.Reset();
    SectionMesh.Reset();
}
void UTEFirstPersonBodyComponent::SyncPoseMask()
{
    if (!IsValid(LowerBody1PMesh))
        return;
    const FName Name = Settings().UpperBodyHideBone;
    if (auto *Instance = Cast<UTEBodyPoseInstance>(LowerBody1PMesh->GetAnimInstance()))
    {
        Instance->Source = Body3PMesh;
        Instance->MaskRoot = Name;
    }
    auto *Mesh = LowerBody1PMesh->GetSkeletalMeshAsset();
    const auto &Slots = Settings().LowerBodyHiddenMaterialSlots;
    if (Mesh != SectionMesh.Get() || Slots != LastSectionNames)
    {
        RestoreSections();
        const auto *Render = Mesh ? Mesh->GetResourceForRendering() : nullptr;
        if (Render)
        {
            SectionMesh = Mesh;
            LastSectionNames = Slots;
            for (FName SlotName : Slots)
            {
                const int32 Id = LowerBody1PMesh->GetMaterialIndex(SlotName);
                if (Id == INDEX_NONE)
                    continue;
                for (int32 L = 0; L < Render->LODRenderData.Num(); ++L)
                {
                    const auto &Sections = Render->LODRenderData[L].RenderSections;
                    if (!LowerBody1PMesh->IsMaterialSectionShown(Id, L))
                        continue;
                    for (int32 I = 0; I < Sections.Num(); ++I)
                        if (Sections[I].MaterialIndex == Id)
                        {
                            LowerBody1PMesh->ShowMaterialSection(Id, I, false, L);
                            HiddenSections.Emplace(Id, I, L);
                        }
                }
            }
        }
    }
    if (ActiveMask != Name || Mesh != MaskMesh.Get())
    {
        if (bMaskOwned && Mesh == MaskMesh.Get())
            LowerBody1PMesh->UnHideBoneByName(ActiveMask);
        ActiveMask = Name;
        MaskMesh = Mesh;
        bMaskOwned = false;
    }
    if (Mesh && LowerBody1PMesh->GetBoneIndex(Name) != INDEX_NONE && !LowerBody1PMesh->IsBoneHiddenByName(Name))
    {
        LowerBody1PMesh->HideBoneByName(Name, PBO_None);
        bMaskOwned = true;
    }
}
void UTEFirstPersonBodyComponent::Restore(UPrimitiveComponent &P, const FFlags &F)
{
    P.SetOnlyOwnerSee(F.OnlyOwner);
    P.SetOwnerNoSee(F.OwnerHidden);
    P.SetCastShadow(F.Cast);
    P.SetCastHiddenShadow(F.HiddenShadow);
    P.SetVisibility(F.Visible);
    if (P.bCastDynamicShadow != F.Dynamic)
    {
        P.bCastDynamicShadow = F.Dynamic;
        P.MarkRenderStateDirty();
    }
}
void UTEFirstPersonBodyComponent::Visit(USceneComponent *Node, bool Full, bool Root)
{
    if (!IsValid(Node) || (!Root && (Node == Arms1PMesh || Node == LowerBody1PMesh || Node == Body3PMesh)))
        return;
    if (auto *P = Cast<UPrimitiveComponent>(Node))
    {
        FFlags *F = Original.Find(P);
        if (!F)
            F = &Original.Add(P, {bool(P->bOnlyOwnerSee), bool(P->bOwnerNoSee), bool(P->CastShadow),
                                  bool(P->bCastHiddenShadow), bool(P->bCastDynamicShadow), P->GetVisibleFlag(),
                                  Generation});
        F->Generation = Generation;
        const bool Shadow = Full && ShadowOverride.Get(Settings().bEnableFullBodyShadow);
        P->SetOnlyOwnerSee(!Full);
        P->SetOwnerNoSee(Full && bLocal);
        P->SetCastShadow(Shadow);
        P->SetCastHiddenShadow(Shadow && bLocal);
        if (P->bCastDynamicShadow != Shadow)
        {
            P->bCastDynamicShadow = Shadow;
            P->MarkRenderStateDirty();
        }
        // Restrict 1P visibility per owner. Keep equipment intentionally disabled by the character disabled.
        const bool Visible = (Root || F->Visible) && (Full || bLocal);
        if (P->GetVisibleFlag() != Visible)
            P->SetVisibility(Visible);
    }
    for (USceneComponent *Child : Node->GetAttachChildren())
        Visit(Child, Full, false);
}
void UTEFirstPersonBodyComponent::SyncLayers()
{
    bLocal = IsLocalView();
    ++Generation;
    if (IsValid(Body3PMesh))
        Body3PMesh->VisibilityBasedAnimTickOption =
            bLocal ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : SavedTick;
    Visit(Body3PMesh, true, true);
    Visit(Arms1PMesh, false, true);
    Visit(LowerBody1PMesh, false, true);
    for (auto It = Original.CreateIterator(); It; ++It)
        if (!It.Key().IsValid() || It.Value().Generation != Generation)
        {
            if (auto *P = It.Key().Get())
                Restore(*P, It.Value());
            It.RemoveCurrent();
        }
}
void UTEFirstPersonBodyComponent::UnbindMeshes()
{
    for (const auto &Pair : Original)
        if (auto *P = Pair.Key.Get())
            Restore(*P, Pair.Value);
    Original.Empty();
    RestoreSections();
    if (IsValid(Body3PMesh))
        Body3PMesh->VisibilityBasedAnimTickOption = SavedTick;
    if (IsValid(LowerBody1PMesh))
    {
        if (bMaskOwned && MaskMesh.Get() == LowerBody1PMesh->GetSkeletalMeshAsset())
            LowerBody1PMesh->UnHideBoneByName(ActiveMask);
        if (IsValid(Body3PMesh))
            LowerBody1PMesh->RemoveTickPrerequisiteComponent(Body3PMesh);
        LowerBody1PMesh->SetRelativeLocation(RestLower);
        LowerBody1PMesh->SetAnimInstanceClass(SavedClass);
        LowerBody1PMesh->AnimationData = SavedAnimation;
        LowerBody1PMesh->SetAnimationMode(SavedMode);
        if (SavedLeader.IsValid())
            LowerBody1PMesh->SetLeaderPoseComponent(SavedLeader.Get());
    }
    Arms1PMesh = nullptr;
    LowerBody1PMesh = nullptr;
    Body3PMesh = nullptr;
    ActiveMask = NAME_None;
    MaskMesh.Reset();
    bMaskOwned = false;
    Retraction = 0;
    SavedClass = nullptr;
    SavedLeader.Reset();
}
void UTEFirstPersonBodyComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    UnbindMeshes();
    Super::EndPlay(Reason);
}
void UTEFirstPersonBodyComponent::SetIsLocallyControlled(bool Local)
{
    LocalOverride = Local;
    SyncLayers();
}
void UTEFirstPersonBodyComponent::UsePawnLocalControl()
{
    LocalOverride.Reset();
    SyncLayers();
}
void UTEFirstPersonBodyComponent::SetShadowCastingEnabled(bool Enabled)
{
    ShadowOverride = Enabled;
    SyncLayers();
}
void UTEFirstPersonBodyComponent::UsePresetShadowSetting()
{
    ShadowOverride.Reset();
    SyncLayers();
}
void UTEFirstPersonBodyComponent::UpdateForPitch(double Pitch, double Dt)
{
    if (!IsValid(LowerBody1PMesh) || !FMath::IsFinite(Pitch) || !FMath::IsFinite(Dt))
        return;
    const auto &S = Settings();
    const double Target = bLocal ? S.GetDesiredRetraction(Pitch) : 0.;
    const double Weight =
        S.ResponsePerSecond <= 0 ? 1. : 1. - FMath::Exp(-S.ResponsePerSecond * FMath::Max(0., Dt));
    Retraction = FMath::Lerp(Retraction, Target, Weight);
    const FVector LocalOffset =
        bLocal ? S.LowerBodyOffset - FVector::ForwardVector * Retraction : FVector::ZeroVector;
    const FVector WorldDelta = GetOwner()->GetActorQuat().RotateVector(LocalOffset);
    auto *Parent = LowerBody1PMesh->GetAttachParent();
    const FTransform Attach =
        Parent ? Parent->GetSocketTransform(LowerBody1PMesh->GetAttachSocketName()) : FTransform::Identity;
    LowerBody1PMesh->SetRelativeLocation(RestLower + Attach.InverseTransformVector(WorldDelta));
}
void UTEFirstPersonBodyComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction *Tick)
{
    Super::TickComponent(Dt, Type, Tick);
    if (!Body3PMesh)
        return;
    SyncPoseMask();
    SyncLayers();
    const auto *Pawn = Cast<APawn>(GetOwner());
    double Pitch = Pawn ? Pawn->GetViewRotation().Pitch : GetOwner()->GetActorRotation().Pitch;
    if (Pawn)
        if (const auto *PC = Cast<APlayerController>(Pawn->GetController());
            PC && PC->IsLocalController() && PC->PlayerCameraManager)
            Pitch = PC->PlayerCameraManager->GetCameraRotation().Pitch;
    UpdateForPitch(Pitch, Dt);
}
