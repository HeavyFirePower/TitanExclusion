#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "TEWeaponProceduralComponent.h"
#include "TEWeaponProceduralDataAsset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTESpringTimingTest,"TitanExclusion.ProceduralAnimation.SpringTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTESpringTimingTest::RunTest(const FString&)
{
    double MaxX = 0, MaxV = 0, MaxVector = 0, MaxAngle = 0;
    for (const double Ratio : {0., .37, 1., 2.7})
    {
        for (const int32 Fps : {60,90,120,144,240,0})
        {
            FTESpringDamperFloat Ref{2.,-3.}, Value=Ref;
            FTESpringDamperVector Vec;
            Vec.Position={2,4,-2}; Vec.Velocity={-3,-6,3};
            FTESpringDamperRotator Rotation;
            Rotation.Position=FRotator(2,179,-2); Rotation.Velocity=FRotator(-3,-3,3);
            double Time=0;
            int32 Frame=0;
            for (int32 I=1; I<=90; ++I)
            {
                const double End = I/30.;
                const double Goal = I<35 ? 1. : -2.;
                Ref.Advance(Goal,2.4,Ratio,1./30.);
                // Sample the same physical times. Include nonuniform frames and split at input changes.
                while (Time+1.e-13<End)
                {
                    const int32 Jitter[] = {63,233,87,177,112,240};
                    const double Dt = FMath::Min(End-Time,1./(Fps ? Fps : Jitter[Frame++%6]));
                    Value.Advance(Goal,2.4,Ratio,Dt);
                    Vec.Advance(FVector(Goal,2*Goal,-Goal),2.4,Ratio,Dt);
                    Rotation.Advance(FRotator(Goal,FRotator::NormalizeAxis(177+Goal),-Goal),2.4,Ratio,Dt);
                    Time+=Dt;
                }
                MaxX=FMath::Max(MaxX,FMath::Abs(Value.Position-Ref.Position));
                MaxV=FMath::Max(MaxV,FMath::Abs(Value.Velocity-Ref.Velocity));
                MaxVector=FMath::Max(MaxVector,(Vec.Position-FVector(1,2,-1)*Ref.Position).Size());
                MaxAngle=FMath::Max(MaxAngle,FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Position.Yaw,177+Ref.Position)));
            }
        }
    }
    TestTrue(TEXT("Scalar, vector and angular paths agree at shared times"),
        MaxX<1.e-10 && MaxV<1.e-9 && MaxVector<1.e-9 && MaxAngle<1.e-9);
    FTESpringDamperFloat Closed{1,0};
    Closed.Advance(0,1.,1.,.5);
    const double U=.5*UE_TWO_PI;
    TestTrue(TEXT("Independent critical damping solution"),FMath::Abs(Closed.Position-(1+U)*FMath::Exp(-U))<1.e-12);
    FTESpringDamperFloat Hitch{-3,10000};
    Hitch.Advance(2,250,15,4);
    TestTrue(TEXT("Overdamped four-second hitch converges without overflow"),FMath::IsNearlyEqual(Hitch.Position,2.,1.e-10) && FMath::IsNearlyZero(Hitch.Velocity,1.e-9));
    FTESpringDamperRotator Seam;
    Seam.Position.Yaw=179; Seam.Advance(FRotator(0,-179,0),3,1,.02);
    TestTrue(TEXT("Angular spring takes short arc over 180"),Seam.Position.Yaw>179 && Seam.Velocity.Yaw>0);
    AddInfo(FString::Printf(TEXT("Timing: max position %.3g; velocity %.3g; vector %.3g; angle %.3g deg"),MaxX,MaxV,MaxVector,MaxAngle));
    return true;
}

namespace
{
struct FTrace
{
    TArray<FTransform> Poses;
    double Peak=0, Horizontal=0, Residual=0;
    FRotator FinalKick;
};
FTrace Replay(UTEWeaponProceduralDataAsset* Preset,int Hz)
{
    auto* Comp=NewObject<UTEWeaponProceduralComponent>();
    Comp->Preset=Preset;
    FTrace Out;
    for (int32 Deci=0;Deci<40;++Deci)
    {
        FTEProceduralInput In;
        if (Deci<6) { In.LocalVelocity=FVector(175,170,0); In.LookRate=FVector2D(90,-55); }
        if (Deci>=6 && Deci<16) Comp->TriggerRecoilImpulse();
        if (Deci==18) Comp->NotifyJumpOrLand(false);
        if (Deci==21) Comp->NotifyJumpOrLand(true);
        // Exact 100 ms input/event boundaries independent of the rendering cadence.
        double Left=.1;
        while (Left>1.e-12)
        {
            const double H=FMath::Min(Left,1./Hz);
            Comp->AdvanceSimulation(H,In);
            Out.Peak=FMath::Max(Out.Peak,Comp->GetRecoilRotation().Pitch);
            Out.Horizontal=FMath::Max(Out.Horizontal,FMath::Abs(Comp->GetRecoilRotation().Yaw));
            Left-=H;
        }
        Out.Poses.Add(Comp->FinalProceduralTransform);
    }
    Out.FinalKick=Comp->GetRecoilRotation();
    Out.Residual=FMath::Max(Out.FinalKick.GetManhattanDistance(FRotator::ZeroRotator),Comp->GetRecoilTranslation().Size());
    return Out;
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEProceduralMotionTest,"TitanExclusion.ProceduralAnimation.MotionAndBurst",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTEProceduralMotionTest::RunTest(const FString&)
{
    for (const TCHAR* Kind : {TEXT("AssaultRifle"),TEXT("SMG"),TEXT("SniperRifle")})
    {
        const FString Path=FString::Printf(TEXT("/TEProceduralAnimation/Presets/DA_ProcAnim_%s_01.DA_ProcAnim_%s_01"),Kind,Kind);
        auto* Preset=LoadObject<UTEWeaponProceduralDataAsset>(nullptr,*Path);
        if (!TestNotNull(TEXT("Saved preset"),Preset)) continue;
        TestTrue(TEXT("Authored, looping breathing curve"),Preset->BreathingCurve.GetRichCurveConst()->GetNumKeys()>=5);
        const FTrace Ref=Replay(Preset,240);
        double MaxPos=0, MaxRot=0;
        for (const int32 Rate : {60,90,120,144})
        {
            const FTrace Trace=Replay(Preset,Rate);
            for (int32 I=0;I<Ref.Poses.Num();++I)
            {
                MaxPos=FMath::Max(MaxPos,FVector::Distance(Trace.Poses[I].GetLocation(),Ref.Poses[I].GetLocation()));
                MaxRot=FMath::Max(MaxRot,(Trace.Poses[I].Rotator()-Ref.Poses[I].Rotator()).GetNormalized().GetManhattanDistance(FRotator::ZeroRotator));
            }
        }
        TestTrue(TEXT("Cross-rate input replay agrees"),MaxPos<1.e-8 && MaxRot<1.e-7);
        TestTrue(TEXT("Ten impulses kick upward, vary horizontally and settle"),Ref.Peak>.3 && Ref.Horizontal>.01 && Ref.Residual<.0001);
        auto* One=NewObject<UTEWeaponProceduralComponent>();One->Preset=Preset;One->TriggerRecoilImpulse();
        double IsolatedPeak=0;
        for(int I=0;I<120;++I){One->AdvanceSimulation(1./240.,{});IsolatedPeak=FMath::Max(IsolatedPeak,One->GetRecoilRotation().Pitch);}
        TestTrue(TEXT("Overlapping impulses accumulate"),Ref.Peak>IsolatedPeak*1.05);
        auto* Idle=NewObject<UTEWeaponProceduralComponent>();Idle->Preset=Preset;
        auto* Walk=NewObject<UTEWeaponProceduralComponent>();Walk->Preset=Preset;
        FTEProceduralInput In;In.LocalVelocity=FVector(Preset->WalkSpeed,0,0);
        double WalkTravel=0,SprintTravel=0;
        for(int I=0;I<240;++I)
        {
            Idle->AdvanceSimulation(1./240.,{});Walk->AdvanceSimulation(1./240.,In);
            WalkTravel=FMath::Max(WalkTravel,(Walk->FinalProceduralTransform.GetLocation()-Idle->FinalProceduralTransform.GetLocation()).Size());
        }
        auto* Sprint=NewObject<UTEWeaponProceduralComponent>();Sprint->Preset=Preset;
        auto* Still=NewObject<UTEWeaponProceduralComponent>();Still->Preset=Preset;
        In.LocalVelocity=FVector(Preset->SprintSpeed,0,0);
        for (int I=0;I<240;++I)
        {
            Sprint->AdvanceSimulation(1./240.,In);Still->AdvanceSimulation(1./240.,{});
            SprintTravel=FMath::Max(SprintTravel,(Sprint->FinalProceduralTransform.GetLocation()-Still->FinalProceduralTransform.GetLocation()).Size());
        }
        auto* Look=NewObject<UTEWeaponProceduralComponent>();Look->Preset=Preset;
        auto* Baseline=NewObject<UTEWeaponProceduralComponent>();Baseline->Preset=Preset;
        In={};In.LookRate=FVector2D(160,0);Look->AdvanceSimulation(.4,In);Baseline->AdvanceSimulation(.4,{});
        const FRotator Lag=(Look->FinalProceduralTransform.Rotator()-Baseline->FinalProceduralTransform.Rotator()).GetNormalized();
        TestTrue(TEXT("Travel, sprint, yaw lag and tilt respond"),WalkTravel>.1 && SprintTravel>WalkTravel && Lag.Yaw<-.5 && Lag.Roll<-.5);
        auto* Left=NewObject<UTEWeaponProceduralComponent>();Left->Preset=Preset;
        auto* Right=NewObject<UTEWeaponProceduralComponent>();Right->Preset=Preset;
        In={};In.LocalVelocity.Y=Preset->WalkSpeed;Right->AdvanceSimulation(.35,In);
        In.LocalVelocity.Y=-Preset->WalkSpeed;Left->AdvanceSimulation(.35,In);
        TestTrue(TEXT("Left and right strafes have opposite bank contributions"),
            Left->FinalProceduralTransform.Rotator().Roll-Right->FinalProceduralTransform.Rotator().Roll>3.);
        Left->NotifyJumpOrLand(false);In={};Left->AdvanceSimulation(.025,In);Right->AdvanceSimulation(.025,In);
        TestTrue(TEXT("Jump lifts the viewmodel"),Left->FinalProceduralTransform.GetLocation().Z>Right->FinalProceduralTransform.GetLocation().Z+.02);
        Baseline->NotifyJumpOrLand(true);Baseline->AdvanceSimulation(.025,{});Look->AdvanceSimulation(.025,{});
        TestTrue(TEXT("Landing has downward displacement"),Baseline->FinalProceduralTransform.GetLocation().Z<Look->FinalProceduralTransform.GetLocation().Z-.05);
        AddInfo(FString::Printf(TEXT("%s: single peak %.5f deg; 10-shot peak %.5f deg; yaw %.5f deg; residual %.3g; walk/sprint %.4f/%.4f cm; replay delta %.3g cm / %.3g deg"),
            Kind,IsolatedPeak,Ref.Peak,Ref.Horizontal,Ref.Residual,WalkTravel,SprintTravel,MaxPos,MaxRot));
    }
    return true;
}
#endif
