#pragma once
#include "GameFramework/Pawn.h"
#include "GameFramework/GameModeBase.h"
#include "TEOpticsShowcase.generated.h"
class UCameraComponent;
class UStaticMeshComponent;
class UTEScopeOpticComponent;
class UTEScopeOpticDataAsset;
UCLASS()
class TEDUALRENDEROPTICS_API ATEOpticsShowcase : public APawn
{
    GENERATED_BODY()
  public:
    ATEOpticsShowcase();
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Aperture;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Housing;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTEScopeOpticComponent> Optics;
    UPROPERTY(EditAnywhere) TArray<TObjectPtr<UTEScopeOpticDataAsset>> Profiles;
    void Select(int32 Index);
    virtual void PawnClientRestart() override;
    virtual void SetupPlayerInputComponent(UInputComponent *Input) override;

  private:
    void One();
    void Four();
    void Eight();
    void Toggle();
    void Kick();
    void Hip();
    void Aim();
};
UCLASS()
class TEDUALRENDEROPTICS_API ATEOpticsShowcaseMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    ATEOpticsShowcaseMode()
    {
        DefaultPawnClass = nullptr;
    }
};
