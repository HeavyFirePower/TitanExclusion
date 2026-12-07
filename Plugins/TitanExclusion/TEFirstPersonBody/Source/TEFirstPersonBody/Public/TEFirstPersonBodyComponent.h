#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "TEFirstPersonBodyComponent.generated.h"

class UTEFirstPersonBodyDataAsset;

UCLASS(ClassGroup = (Animation), meta = (BlueprintSpawnableComponent))
class TEFIRSTPERSONBODY_API UTEFirstPersonBodyComponent : public UActorComponent
{
    GENERATED_BODY()
  public:
    UTEFirstPersonBodyComponent();
    UPROPERTY(EditAnywhere, Category = "First Person Body") TObjectPtr<UTEFirstPersonBodyDataAsset> Preset;
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Layers") TObjectPtr<USkeletalMeshComponent> Arms1PMesh;
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Layers")
    TObjectPtr<USkeletalMeshComponent> LowerBody1PMesh;
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Layers") TObjectPtr<USkeletalMeshComponent> Body3PMesh;
    bool BindMeshes(USkeletalMeshComponent *Arms, USkeletalMeshComponent *Lower, USkeletalMeshComponent *Full);
    void UnbindMeshes();
    void SetIsLocallyControlled(bool bLocal);
    void UsePawnLocalControl();
    void SetShadowCastingEnabled(bool bEnable);
    void UsePresetShadowSetting();
    void UpdateForPitch(double ViewPitchDegrees, double DeltaSeconds);
    double GetRetractionCm() const
    {
        return Retraction;
    }
    virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction *Tick) override;

  protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
    struct FFlags
    {
        bool OnlyOwner, OwnerHidden, Cast, HiddenShadow, Dynamic, Visible;
        uint32 Generation;
    };
    TMap<TWeakObjectPtr<UPrimitiveComponent>, FFlags> Original;
    uint32 Generation = 0;
    void SyncLayers();
    void Visit(USceneComponent *Node, bool Full, bool Root);
    static void Restore(UPrimitiveComponent &P, const FFlags &Flags);
    void SyncPoseMask();
    void RestoreSections();
    TArray<FIntVector> HiddenSections;
    TArray<FName> LastSectionNames;
    TWeakObjectPtr<USkeletalMesh> SectionMesh;
    const UTEFirstPersonBodyDataAsset &Settings() const;
    bool IsLocalView() const;
    TOptional<bool> LocalOverride, ShadowOverride;
    bool bLocal = false, bMaskOwned = false;
    FName ActiveMask;
    TWeakObjectPtr<USkeletalMesh> MaskMesh;
    FVector RestLower = FVector::ZeroVector;
    double Retraction = 0;
    EVisibilityBasedAnimTickOption SavedTick = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    EAnimationMode::Type SavedMode = EAnimationMode::AnimationBlueprint;
    UPROPERTY(Transient) TSubclassOf<UAnimInstance> SavedClass;
    UPROPERTY(Transient) FSingleAnimationPlayData SavedAnimation;
    TWeakObjectPtr<USkinnedMeshComponent> SavedLeader;
};
