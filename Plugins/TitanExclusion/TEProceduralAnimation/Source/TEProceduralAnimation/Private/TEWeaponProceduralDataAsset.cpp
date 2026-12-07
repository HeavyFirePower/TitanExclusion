#include "TEWeaponProceduralDataAsset.h"

UTEWeaponProceduralDataAsset::UTEWeaponProceduralDataAsset()
{
    FRichCurve& Curve = BreathingCurve.EditorCurveData;
    // Match the slope at both ends to loop a complete breath without a seam.
    for (int32 I=0; I<=4; ++I)
    {
        const float Phase = I*.25f;
        const FKeyHandle Key = Curve.AddKey(Phase,FMath::Sin(UE_TWO_PI*Phase));
        FRichCurveKey& Point = Curve.GetKey(Key);
        Point.InterpMode = RCIM_Cubic;
        Point.TangentMode = RCTM_User;
        Point.ArriveTangent = Point.LeaveTangent = UE_TWO_PI*FMath::Cos(UE_TWO_PI*Phase);
    }
}
