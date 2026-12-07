#pragma once
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/StaticMeshActor.h"
#include "Camera/CameraActor.h"
#include "TEWaterShowcase.generated.h"

UCLASS()
class TEWATERSYSTEM_API ATEWaterShowcaseCharacter : public ACharacter
{
    GENERATED_BODY()
  public:
    ATEWaterShowcaseCharacter();
    virtual void Tick(float Dt) override;
};
UCLASS()
class TEWATERSYSTEM_API ATEWaterShowcaseMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    ATEWaterShowcaseMode();
};
UCLASS()
class TEWATERSYSTEM_API ATEWaterReviewCamera : public ACameraActor
{
    GENERATED_BODY()
  public:
    ATEWaterReviewCamera();
};
UCLASS()
class TEWATERSYSTEM_API ATEWaterFloat : public AStaticMeshActor
{
    GENERATED_BODY()
  public:
    ATEWaterFloat();
};
