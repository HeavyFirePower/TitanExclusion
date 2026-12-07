#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TEWeaponAttachmentDataAsset.h"
#include "TEWeaponModularComponent.generated.h"

class UMeshComponent;
class UStaticMeshComponent;
class UTEWeaponProceduralComponent;
class UTEScopeOpticComponent;
class APlayerController;

DECLARE_MULTICAST_DELEGATE_OneParam(FTEWeaponModularityUpdated, const FTEAggregatedWeaponStats&);

USTRUCT()
struct FTEEquippedAttachment
{
    GENERATED_BODY()
    UPROPERTY(Transient) TObjectPtr<UTEWeaponAttachmentDataAsset> Data;
    UPROPERTY(Transient) TObjectPtr<UMeshComponent> Mesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Lens;
};

UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class TEWEAPONMODULARITY_API UTEWeaponModularComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UTEWeaponModularComponent();
    UPROPERTY(EditAnywhere, Category="Base sockets") FName IronEyeSocket = TEXT("Socket_IronAim");
    UPROPERTY(EditAnywhere, Category="Base sockets") FName BaseMuzzleSocket = TEXT("Socket_MuzzleExit");
    bool BindWeaponMesh(UMeshComponent* Mesh, USceneComponent* IronVisual = nullptr);
    void BindViewSystems(UTEWeaponProceduralComponent* Animation, UTEScopeOpticComponent* Optics,
                         APlayerController* Viewer, bool bFirstPersonProjection = true);
    bool EquipAttachment(UTEWeaponAttachmentDataAsset* Data);
    bool RemoveAttachment(ETEAttachmentSlotType Slot);
    bool ApplyBuildPreset(const UTEWeaponBuildPresetDataAsset* Preset);
    bool ClearAttachments();
    UMeshComponent* GetAttachmentMesh(ETEAttachmentSlotType Slot) const;
    FTransform GetActiveOpticEyeRelativeTransform() const;
    FTransform GetEffectiveMuzzleRelativeTransform() const;
    const FTEAggregatedWeaponStats& GetAggregatedStats() const { return Stats; }
    FTEWeaponModularityUpdated OnWeaponModularityUpdated;
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    using FLoadout = TMap<ETEAttachmentSlotType, UTEWeaponAttachmentDataAsset*>;
    FLoadout CurrentLoadout() const;
    bool Commit(const FLoadout& Desired);
    bool SpawnPart(UTEWeaponAttachmentDataAsset* Data, FTEEquippedAttachment& Part);
    void RefreshPresentation();
    void Release();
    FTransform SocketRelative(const UMeshComponent* Mesh, FName Socket) const;
    UPROPERTY(Transient) TMap<ETEAttachmentSlotType, FTEEquippedAttachment> Equipped;
    UPROPERTY(Transient) FTEAggregatedWeaponStats Stats;
    TWeakObjectPtr<UMeshComponent> Weapon;
    TWeakObjectPtr<USceneComponent> Iron;
    TWeakObjectPtr<UTEWeaponProceduralComponent> AnimationView;
    TWeakObjectPtr<UTEScopeOpticComponent> ScopeView;
    TWeakObjectPtr<APlayerController> LocalViewer;
    TWeakObjectPtr<UStaticMeshComponent> BoundLens;
    bool bUse1P = true, bIronVisible = true;
};
