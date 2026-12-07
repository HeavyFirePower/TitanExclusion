#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "TEFirstPersonBodyDataAsset.generated.h"

UCLASS()
class TEFIRSTPERSONBODY_API UTEFirstPersonBodyDataAsset : public UDataAsset
{
    GENERATED_BODY()
  public:
    UTEFirstPersonBodyDataAsset();
    UPROPERTY(EditAnywhere, Category = "Pose") FName UpperBodyHideBone = TEXT("spine_03");
    UPROPERTY(EditAnywhere, Category = "Pose") TArray<FName> LowerBodyHiddenMaterialSlots;
    // Character-local centimetres (X forward, Z up), independent of the skeleton import axes.
    UPROPERTY(EditAnywhere, Category = "Pose") FVector LowerBodyOffset = FVector(-1, 0, 0);
    UPROPERTY(EditAnywhere, Category = "Retraction", meta = (ClampMin = "0", ClampMax = "90"))
    double StartDownPitch = 22;
    UPROPERTY(EditAnywhere, Category = "Retraction", meta = (ClampMin = "0", ClampMax = "90"))
    double FullDownPitch = 85;
    UPROPERTY(EditAnywhere, Category = "Retraction", meta = (ClampMin = "0")) double MaxRetractionCm = 10;
    UPROPERTY(EditAnywhere, Category = "Retraction", meta = (ClampMin = "0")) double ResponsePerSecond = 17;
    UPROPERTY(EditAnywhere, Category = "Retraction") FRuntimeFloatCurve RetractionCurve;
    UPROPERTY(EditAnywhere, Category = "Shadow") bool bEnableFullBodyShadow = true;
    double GetDesiredRetraction(double Pitch) const;
};
