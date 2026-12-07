#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TEWeaponAttachmentDataAsset.generated.h"

class USkeletalMesh;
class UStaticMesh;
class UTEScopeOpticDataAsset;

UENUM()
enum class ETEAttachmentSlotType : uint8
{
    Optic, Muzzle, Barrel, Underbarrel, Magazine, Stock, TacticalSide
};

USTRUCT()
struct TEWEAPONMODULARITY_API FTEWeaponStatMultipliers
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Tuning", meta=(ClampMin="0.001")) float VerticalRecoil = 1;
    UPROPERTY(EditAnywhere, Category="Tuning", meta=(ClampMin="0.001")) float HorizontalRecoil = 1;
    UPROPERTY(EditAnywhere, Category="Tuning", meta=(ClampMin="0.001")) float ADSSpeed = 1;
    UPROPERTY(EditAnywhere, Category="Tuning", meta=(ClampMin="0.001")) float Mobility = 1;
    UPROPERTY(EditAnywhere, Category="Tuning", meta=(ClampMin="0.001")) float EffectiveRange = 1;
};

USTRUCT()
struct TEWEAPONMODULARITY_API FTEAggregatedWeaponStats : public FTEWeaponStatMultipliers
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, Category="Sockets") FTransform MuzzleRelative = FTransform::Identity;
    UPROPERTY(VisibleAnywhere, Category="Sockets") FTransform OpticEyeRelative = FTransform::Identity;
};

UCLASS()
class TEWEAPONMODULARITY_API UTEWeaponAttachmentDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Mount") ETEAttachmentSlotType Slot = ETEAttachmentSlotType::Optic;
    UPROPERTY(EditAnywhere, Category="Mount") TObjectPtr<UStaticMesh> StaticMesh;
    UPROPERTY(EditAnywhere, Category="Mount") TObjectPtr<USkeletalMesh> SkeletalMesh;
    UPROPERTY(EditAnywhere, Category="Mount") FName MountSocket;
    UPROPERTY(EditAnywhere, Category="Mount") FName EyeSocket = NAME_None;
    UPROPERTY(EditAnywhere, Category="Mount") FName MuzzleSocket = NAME_None;
    UPROPERTY(EditAnywhere, Category="Mount") bool bReplacesIronSight = false;
    UPROPERTY(EditAnywhere, Category="Mount") TSet<ETEAttachmentSlotType> ExclusiveSlots;
    UPROPERTY(EditAnywhere, Category="Tuning") FTEWeaponStatMultipliers Modifiers;
    // An independent optical plane at its own socket leaves the housing material intact.
    UPROPERTY(EditAnywhere, Category="Lens") TObjectPtr<UStaticMesh> LensMesh;
    UPROPERTY(EditAnywhere, Category="Lens") FName LensSocket;
    UPROPERTY(EditAnywhere, Category="Lens") TObjectPtr<UTEScopeOpticDataAsset> OpticProfile;
    UPROPERTY(EditAnywhere, Category="Lens", meta=(ClampMin="0.01")) float LensRadiusCm = 1;
};

UCLASS()
class TEWEAPONMODULARITY_API UTEWeaponBuildPresetDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Assembly") TArray<TObjectPtr<UTEWeaponAttachmentDataAsset>> Attachments;
};
