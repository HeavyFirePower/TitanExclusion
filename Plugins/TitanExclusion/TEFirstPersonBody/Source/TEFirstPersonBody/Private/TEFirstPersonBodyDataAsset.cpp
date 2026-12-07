#include "TEFirstPersonBodyDataAsset.h"
UTEFirstPersonBodyDataAsset::UTEFirstPersonBodyDataAsset()
{
    FRichCurve &Curve = RetractionCurve.EditorCurveData;
    for (int I = 0; I <= 1; ++I)
    {
        auto &Key = Curve.GetKey(Curve.AddKey(I, I));
        Key.InterpMode = RCIM_Cubic;
        Key.TangentMode = RCTM_User;
        Key.ArriveTangent = Key.LeaveTangent = 0;
    }
}
double UTEFirstPersonBodyDataAsset::GetDesiredRetraction(double Pitch) const
{
    const double Down = FMath::Clamp(-FRotator::NormalizeAxis(Pitch), 0., 90.);
    const double T =
        FMath::Clamp((Down - StartDownPitch) / FMath::Max(.001, FullDownPitch - StartDownPitch), 0., 1.);
    const auto *Curve = RetractionCurve.GetRichCurveConst();
    const double Weight = Curve && Curve->GetNumKeys() ? Curve->Eval(T) : T * T * (3. - 2. * T);
    return FMath::Max(0., MaxRetractionCm) * FMath::Clamp(Weight, 0., 1.);
}
