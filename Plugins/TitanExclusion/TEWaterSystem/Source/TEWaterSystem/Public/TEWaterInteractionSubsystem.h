#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TEWaterInteractionSubsystem.generated.h"

class ATEWaterBodyActor;
class UTextureRenderTarget2D;
class UMaterialParameterCollection;

UCLASS()
class TEWATERSYSTEM_API UTEWaterInteractionSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
  public:
    UFUNCTION(BlueprintCallable, Category = "Water")
    void AddWaterRipple(FVector WorldLocation, float Radius, float Strength);
    ATEWaterBodyActor *FindBody(FVector Position, float AboveSurfaceAllowance = 0.f) const;
    void RegisterBody(ATEWaterBodyActor *Body);
    void UnregisterBody(ATEWaterBodyActor *Body);
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(UTEWaterInteractionSubsystem, STATGROUP_Tickables);
    }
    virtual bool IsTickableInEditor() const override
    {
        return true;
    }
    virtual void Deinitialize() override;
    UTextureRenderTarget2D *GetHeightField() const
    {
        return Fields[ReadIndex];
    }
    FVector2D GetFieldOrigin() const
    {
        return Origin;
    }
    static constexpr float CellSize = 4.f;

  private:
    friend class FTEWaterFunctionalTest;
    bool EnsureFields();
    void Step(FVector2D NewOrigin);
    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> Fields[2];
    UPROPERTY(Transient)
    TObjectPtr<UMaterialParameterCollection> Collection;
    TArray<TWeakObjectPtr<ATEWaterBodyActor>> Bodies;
    struct FImpulse
    {
        FVector2D P;
        float R, S;
    };
    TArray<FImpulse> Pending;
    FVector2D Origin = FVector2D::ZeroVector;
    float Accumulator = 0;
    int32 ReadIndex = 0;
    bool HasOrigin = false;
};
