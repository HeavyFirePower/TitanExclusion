#pragma once
#include "CoreMinimal.h"

/** Exact solution for a stationary target over Dt seconds. Velocities are units per second. */
struct TEPROCEDURALANIMATION_API FTESpringDamperFloat
{
    double Position = 0.0, Velocity = 0.0;
    void Advance(double Target, double FrequencyHz, double DampingRatio, double Dt);
};

struct TEPROCEDURALANIMATION_API FTESpringDamperVector
{
    FVector Position = FVector::ZeroVector, Velocity = FVector::ZeroVector;
    void Advance(const FVector& Target, double FrequencyHz, double DampingRatio, double Dt);
};

/** Per-axis cosmetic Euler offsets in degrees, following the shortest arc to each target. */
struct TEPROCEDURALANIMATION_API FTESpringDamperRotator
{
    FRotator Position = FRotator::ZeroRotator, Velocity = FRotator::ZeroRotator;
    void Advance(const FRotator& Target, double FrequencyHz, double DampingRatio, double Dt);
};
