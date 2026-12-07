#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TEImpactConfigDataAsset.generated.h"

class UMaterialInstance;
class UNiagaraSystem;
class UPhysicalMaterial;

USTRUCT(BlueprintType)
struct TEIMPACTFX_API FTEImpactFeedback
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Decal", meta=(AllowedClasses="/Script/Engine.MaterialInstance", ToolTip="Use a deferred decal material instance. An empty slot can inherit the fallback."))
    TObjectPtr<UMaterialInstance> DecalMaterial;

    /** Full width in centimetres, before caller scale. */
    UPROPERTY(EditAnywhere, Category="Decal", meta=(ClampMin="0.01", Units="cm"))
    FVector2D SizeRangeCm = FVector2D(6.0, 12.0);

    /** Includes the fade at the end. */
    UPROPERTY(EditAnywhere, Category="Decal", meta=(ClampMin="0.01", Units="s"))
    float Lifetime = 12.0f;

    UPROPERTY(EditAnywhere, Category="Decal", meta=(ClampMin="0", Units="s"))
    float FadeOutDuration = 2.0f;

    UPROPERTY(EditAnywhere, Category="Particles")
    TObjectPtr<UNiagaraSystem> Particles;
};

USTRUCT(BlueprintType)
struct TEIMPACTFX_API FTEImpactSurfaceRule
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Feedback")
    FTEImpactFeedback Impact;

    UPROPERTY(EditAnywhere, Category="Feedback")
    FTEImpactFeedback Footstep;

    /** Disable to keep empty channels silent for this surface. */
    UPROPERTY(EditAnywhere, Category="Fallback")
    bool bInheritEmptySlots = true;
};

UCLASS(BlueprintType)
class TEIMPACTFX_API UTEImpactConfigDataAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Pool", meta=(ClampMin="1", ClampMax="1024"))
    int32 PoolCapacity = 128;

    /** Use one canonical physical material per surface type. Exact material matches have priority. */
    UPROPERTY(EditAnywhere, Category="Surfaces")
    TMap<TObjectPtr<UPhysicalMaterial>, FTEImpactSurfaceRule> SurfaceRules;

    UPROPERTY(EditAnywhere, Category="Surfaces")
    FTEImpactSurfaceRule DefaultRule;

    const FTEImpactSurfaceRule& ResolveSurface(UPhysicalMaterial* Material) const;
};


