#include "TESpringDamper.h"

namespace
{
struct FSpringStep
{
    double A = 1, B = 0, C = 0, D = 1;
    FSpringStep(double Hz, double Z, double T)
    {
        if (!FMath::IsFinite(T) || !FMath::IsFinite(Hz) || !FMath::IsFinite(Z) || T <= 0) return;
        const double W = UE_TWO_PI * FMath::Max(0., Hz);
        if (W == 0) { B = T; return; }
        Z = FMath::Max(0., Z);
        const double Decay = Z * W;
        double CosTerm;
        if (FMath::Abs(Z - 1) < 1.e-12)
        {
            CosTerm = FMath::Exp(-W * T);
            B = T * CosTerm;
        }
        else if (Z < 1)
        {
            const double K = W * FMath::Sqrt((1-Z)*(1+Z));
            const double E = FMath::Exp(-Decay * T);
            CosTerm = E * FMath::Cos(K*T);
            B = E * FMath::Sin(K*T) / K;
        }
        else
        {
            // Both exponents are nonpositive, even for an overdamped hitch.
            const double K = FMath::Sqrt((Z-1)*(Z+1));
            const double Slow = FMath::Exp(-W*T/(Z+K)), Fast = FMath::Exp(-W*T*(Z+K));
            CosTerm = (Slow+Fast)*.5;
            B = (Slow-Fast)/(2*W*K);
        }
        A = CosTerm + Decay*B;
        C = -W*W*B;
        D = CosTerm - Decay*B;
    }
    void Apply(double& X, double& V, double Target) const
    {
        const double Offset = X - Target, OldV = V;
        X = Target + A*Offset + B*OldV;
        V = C*Offset + D*OldV;
    }
};
}
void FTESpringDamperFloat::Advance(double Target, double Hz, double Z, double Dt)
{
    if (FMath::IsFinite(Target)) FSpringStep(Hz,Z,Dt).Apply(Position,Velocity,Target);
}
void FTESpringDamperVector::Advance(const FVector& Target, double Hz, double Z, double Dt)
{
    if (Target.ContainsNaN()) return;
    const FSpringStep S(Hz,Z,Dt);
    for (int I=0; I<3; ++I) S.Apply(Position[I],Velocity[I],Target[I]);
}
void FTESpringDamperRotator::Advance(const FRotator& Target, double Hz, double Z, double Dt)
{
    if (Target.ContainsNaN()) return;
    const FSpringStep S(Hz,Z,Dt);
    auto Axis = [&S](double& X, double& V, double T)
    {
        S.Apply(X,V,X+FMath::FindDeltaAngleDegrees(X,T));
        X = FRotator::NormalizeAxis(X);
    };
    Axis(Position.Pitch,Velocity.Pitch,Target.Pitch);
    Axis(Position.Yaw,Velocity.Yaw,Target.Yaw);
    Axis(Position.Roll,Velocity.Roll,Target.Roll);
}
