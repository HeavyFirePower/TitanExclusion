#include "TEWeaponModularComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "TEScopeOpticComponent.h"
#include "TEWeaponProceduralComponent.h"

namespace
{
using ESlot = ETEAttachmentSlotType;
constexpr ESlot Slots[] = {ESlot::Optic, ESlot::Muzzle, ESlot::Barrel, ESlot::Underbarrel,
                           ESlot::Magazine, ESlot::Stock, ESlot::TacticalSide};
void DestroyPart(FTEEquippedAttachment& P)
{
    if (IsValid(P.Lens)) P.Lens->DestroyComponent();
    if (IsValid(P.Mesh)) P.Mesh->DestroyComponent();
}
void Mount(UMeshComponent* Part, USceneComponent* Parent, FName Socket)
{
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetupAttachment(Parent, Socket);
    Part->GetOwner()->AddInstanceComponent(Part);
    Part->RegisterComponent();
}
bool Positive(float V) { return FMath::IsFinite(V) && V > 0; }
bool ValidStats(const FTEWeaponStatMultipliers& S)
{
    return Positive(S.VerticalRecoil) && Positive(S.HorizontalRecoil) && Positive(S.ADSSpeed)
        && Positive(S.Mobility) && Positive(S.EffectiveRange);
}
}

UTEWeaponModularComponent::UTEWeaponModularComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UTEWeaponModularComponent::BindWeaponMesh(UMeshComponent* Mesh, USceneComponent* IronVisual)
{
    if (!IsValid(Mesh) || Mesh->GetOwner()!=GetOwner() || !Mesh->DoesSocketExist(IronEyeSocket)
        || !Mesh->DoesSocketExist(BaseMuzzleSocket) || (IronVisual && IronVisual->GetOwner()!=GetOwner())) return false;
    if (Weapon == Mesh && Iron == IronVisual) return true;
    Release();
    Weapon = Mesh; Iron = IronVisual;
    bIronVisible = !IronVisual || IronVisual->IsVisible();
    Stats = FTEAggregatedWeaponStats();
    Stats.OpticEyeRelative = GetActiveOpticEyeRelativeTransform();
    Stats.MuzzleRelative = GetEffectiveMuzzleRelativeTransform();
    RefreshPresentation();
    OnWeaponModularityUpdated.Broadcast(Stats);
    return true;
}

void UTEWeaponModularComponent::BindViewSystems(UTEWeaponProceduralComponent* Animation,
    UTEScopeOpticComponent* Optics, APlayerController* Viewer, bool bFirstPersonProjection)
{
    if (ScopeView.IsValid()) ScopeView->BindLens(nullptr, 0, 1, nullptr);
    BoundLens.Reset();
    AnimationView = Animation; ScopeView = Optics; LocalViewer = Viewer; bUse1P = bFirstPersonProjection;
    RefreshPresentation();
}

UTEWeaponModularComponent::FLoadout UTEWeaponModularComponent::CurrentLoadout() const
{
    FLoadout Result;
    for (const auto& Pair : Equipped) Result.Add(Pair.Key, Pair.Value.Data);
    return Result;
}
bool UTEWeaponModularComponent::EquipAttachment(UTEWeaponAttachmentDataAsset* Data)
{
    if (!IsValid(Data)) return false;
    FLoadout Next = CurrentLoadout();
    Next.Add(Data->Slot, Data);
    return Commit(Next);
}
bool UTEWeaponModularComponent::RemoveAttachment(ESlot Slot)
{
    FLoadout Next = CurrentLoadout();
    return Next.Remove(Slot) && Commit(Next);
}
bool UTEWeaponModularComponent::ApplyBuildPreset(const UTEWeaponBuildPresetDataAsset* Preset)
{
    if (!IsValid(Preset)) return false;
    FLoadout Next;
    for (UTEWeaponAttachmentDataAsset* Data : Preset->Attachments)
    {
        if (!IsValid(Data) || Next.Contains(Data->Slot)) return false;
        Next.Add(Data->Slot, Data);
    }
    return Commit(Next);
}
bool UTEWeaponModularComponent::ClearAttachments() { return Commit(FLoadout()); }

bool UTEWeaponModularComponent::SpawnPart(UTEWeaponAttachmentDataAsset* Data, FTEEquippedAttachment& P)
{
    P.Data = Data;
    if (Data->StaticMesh)
    {
        auto* Static = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Static->SetStaticMesh(Data->StaticMesh);
        P.Mesh = Static;
    }
    else
    {
        auto* Skinned = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Skinned->SetSkeletalMeshAsset(Data->SkeletalMesh);
        P.Mesh = Skinned;
    }
    Mount(P.Mesh, Weapon.Get(), Data->MountSocket);
    if (!P.Mesh->IsRegistered() || (Data->Slot == ESlot::Optic && !P.Mesh->DoesSocketExist(Data->EyeSocket))
        || (!Data->MuzzleSocket.IsNone() && !P.Mesh->DoesSocketExist(Data->MuzzleSocket))) return false;
    if (Data->LensMesh)
    {
        if (!P.Mesh->DoesSocketExist(Data->LensSocket) || !Positive(Data->LensRadiusCm)) return false;
        P.Lens = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        P.Lens->SetStaticMesh(Data->LensMesh);
        Mount(P.Lens, P.Mesh, Data->LensSocket);
        if (!P.Lens->IsRegistered()) return false;
    }
    return true;
}

bool UTEWeaponModularComponent::Commit(const FLoadout& Desired)
{
    if (!Weapon.IsValid() || !Weapon->IsRegistered()) return false;
    FTEAggregatedWeaponStats NextStats;
    bool bChanged = Desired.Num()!=Equipped.Num();
    int32 Visited=0;
    for (ESlot Slot : Slots)
    {
        auto* D = Desired.FindRef(Slot);
        if (!D) continue;
        ++Visited;
        if (!IsValid(D) || D->Slot!=Slot || !Weapon->DoesSocketExist(D->MountSocket)
            || bool(D->StaticMesh)==bool(D->SkeletalMesh) || !ValidStats(D->Modifiers)) return false;
        for (ESlot Other : D->ExclusiveSlots) if (Desired.Contains(Other)) return false;
        const auto& M=D->Modifiers;
        NextStats.VerticalRecoil*=M.VerticalRecoil; NextStats.HorizontalRecoil*=M.HorizontalRecoil;
        NextStats.ADSSpeed*=M.ADSSpeed; NextStats.Mobility*=M.Mobility; NextStats.EffectiveRange*=M.EffectiveRange;
        auto* Old=Equipped.Find(Slot);
        bChanged |= !Old || Old->Data!=D;
    }
    if (Visited!=Desired.Num() || !ValidStats(NextStats)) return false;
    if (!bChanged) return true;
    // Stage all changed meshes before detaching anything currently on screen.
    TMap<ESlot,FTEEquippedAttachment> Staged;
    for (ESlot Slot : Slots)
    {
        auto* D=Desired.FindRef(Slot);
        const auto* Old=Equipped.Find(Slot);
        if (D && (!Old || Old->Data!=D) && !SpawnPart(D,Staged.Add(Slot)))
        {
            for (auto& P : Staged) DestroyPart(P.Value);
            return false;
        }
    }
    for (auto It=Equipped.CreateIterator(); It; ++It)
    {
        if (Desired.FindRef(It.Key())==It.Value().Data) continue;
        if (It.Value().Lens && It.Value().Lens==BoundLens.Get() && ScopeView.IsValid())
        {
            ScopeView->BindLens(nullptr,0,1,nullptr);
            BoundLens.Reset();
        }
        DestroyPart(It.Value());
        It.RemoveCurrent();
    }
    Equipped.Append(MoveTemp(Staged));
    Stats=NextStats;
    Stats.OpticEyeRelative=GetActiveOpticEyeRelativeTransform();
    Stats.MuzzleRelative=GetEffectiveMuzzleRelativeTransform();
    RefreshPresentation();
    OnWeaponModularityUpdated.Broadcast(Stats);
    return true;
}

UMeshComponent* UTEWeaponModularComponent::GetAttachmentMesh(ESlot Slot) const
{
    const auto* Part=Equipped.Find(Slot);
    return Part ? Part->Mesh.Get() : nullptr;
}
FTransform UTEWeaponModularComponent::SocketRelative(const UMeshComponent* Mesh,FName Socket) const
{
    if (!IsValid(Mesh) || !Weapon.IsValid()) return FTransform::Identity;
    return Mesh->GetSocketTransform(Socket).GetRelativeTransform(Weapon->GetComponentTransform());
}
FTransform UTEWeaponModularComponent::GetActiveOpticEyeRelativeTransform() const
{
    if (const auto* P=Equipped.Find(ESlot::Optic)) return SocketRelative(P->Mesh,P->Data->EyeSocket);
    return SocketRelative(Weapon.Get(),IronEyeSocket);
}
FTransform UTEWeaponModularComponent::GetEffectiveMuzzleRelativeTransform() const
{
    for (ESlot Slot : {ESlot::Muzzle,ESlot::Barrel})
        if (const auto* P=Equipped.Find(Slot); P && !P->Data->MuzzleSocket.IsNone())
            return SocketRelative(P->Mesh,P->Data->MuzzleSocket);
    return SocketRelative(Weapon.Get(),BaseMuzzleSocket);
}
void UTEWeaponModularComponent::RefreshPresentation()
{
    const auto* P=Equipped.Find(ESlot::Optic);
    if (Iron.IsValid()) Iron->SetVisibility(bIronVisible && !(P && P->Data->bReplacesIronSight));
    if (Weapon.IsValid() && AnimationView.IsValid())
        AnimationView->SetOpticSocketTransform(GetActiveOpticEyeRelativeTransform());
    if (!ScopeView.IsValid()) return;
    UStaticMeshComponent* NextLens = P ? P->Lens.Get() : nullptr;
    if (NextLens && NextLens!=BoundLens.Get())
    {
        ScopeView->SetOpticPreset(P->Data->OpticProfile);
        ScopeView->BindLens(NextLens,0,P->Data->LensRadiusCm,LocalViewer.Get(),bUse1P);
        BoundLens=NextLens;
    }
    if (!NextLens) ScopeView->SetOpticPreset(nullptr);
}
void UTEWeaponModularComponent::Release()
{
    if (ScopeView.IsValid() && BoundLens.IsValid()) ScopeView->BindLens(nullptr,0,1,nullptr);
    BoundLens.Reset();
    if (Iron.IsValid()) Iron->SetVisibility(bIronVisible);
    for (auto& Pair : Equipped) DestroyPart(Pair.Value);
    Equipped.Empty();
    if (AnimationView.IsValid() && Weapon.IsValid()) AnimationView->SetOpticSocketTransform(GetActiveOpticEyeRelativeTransform());
    Weapon.Reset(); Iron.Reset();
}
void UTEWeaponModularComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Release(); Super::EndPlay(Reason);
}
void UTEWeaponModularComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    Release(); Super::OnComponentDestroyed(bDestroyingHierarchy);
}
