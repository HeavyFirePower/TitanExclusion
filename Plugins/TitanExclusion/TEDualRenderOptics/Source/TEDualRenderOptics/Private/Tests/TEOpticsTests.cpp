#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialFunction.h"
#include "Materials/MaterialExpressionFunctionOutput.h"
#include "Tests/AutomationEditorCommon.h"
#include "TEScopeOpticComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TEOpticsShowcase.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Editor.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Slate/SceneViewport.h"

namespace
{
struct FOpticsReadback
{
    FIntPoint Size;
    TArray<FColor> Pixels;
    bool Read(FViewport &V)
    {
        Size = V.GetSizeXY();
        if (!V.ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y || Size.X < 600)
            return false;
        for (auto &P : Pixels)
            P.A = 255;
        return true;
    }
    bool Save(const TCHAR *Name) const
    {
        const FString Dir = FPaths::ProjectSavedDir() / TEXT("Reports/TEDualRenderOptics");
        IFileManager::Get().MakeDirectory(*Dir, true);
        TArray64<uint8> Bytes;
        FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Bytes);
        return FFileHelper::SaveArrayToFile(Bytes, *(Dir / (FString(Name) + TEXT(".png"))));
    }
};
int Luma(FColor P)
{
    return (54 * P.R + 183 * P.G + 19 * P.B) >> 8;
}
bool Start(FAutomationTestBase &Test)
{
    if (GEditor->PlayWorld || GEditor->GetEditorWorldContext().World()->GetOutermost()->GetName() !=
                                  TEXT("/TEDualRenderOptics/Maps/L_DualRenderOptics_Showcase_01"))
    {
        Test.AddError(TEXT("Open the optics showcase map with PIE stopped."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    return true;
}
struct FSession
{
    ATEOpticsShowcase *Rig = nullptr;
    APlayerController *PC = nullptr;
    FSceneViewport *View = nullptr;
    int Step = 0;
    double SampleAfter = 0, Deadline = 0;
    double StartTime = FPlatformTime::Seconds();
    TArray<IConsoleVariable *> SavedCVars;
    ~FSession()
    {
        for (const auto &Old : SavedCVars)
            Old->Unset(ECVF_SetByCode, TEXT("TEOpticsViewportTest"));
    }
    bool Ready()
    {
        UWorld *World = GEditor->PlayWorld;
        PC = World ? World->GetFirstPlayerController() : nullptr;
        Rig = PC ? Cast<ATEOpticsShowcase>(PC->GetPawn()) : nullptr;
        auto *Local = PC ? PC->GetLocalPlayer() : nullptr;
        View = Local && Local->ViewportClient ? Local->ViewportClient->GetGameViewport() : nullptr;
        return Rig && View && Rig->Optics && Rig->Aperture;
    }
    void Setup()
    {
        Rig->SetActorTickEnabled(false);
        View->SetFixedViewportSize(1280, 720);
        for (const auto &Pair : {TPair<const TCHAR *, int32>(TEXT("r.AntiAliasingMethod"), 0),
                                 {TEXT("r.Shadow.Virtual.Cache"), 0},
                                 {TEXT("r.ScreenPercentage"), 100},
                                 {TEXT("r.DynamicRes.OperationMode"), 0},
                                 {TEXT("r.Lumen.DiffuseIndirect.Allow"), 0},
                                 {TEXT("r.Lumen.Reflections.Allow"), 0}})
        {
            if (auto *V = IConsoleManager::Get().FindConsoleVariable(Pair.Key))
            {
                SavedCVars.Add(V);
                V->Set(Pair.Value, ECVF_SetByCode, TEXT("TEOpticsViewportTest"));
            }
        }
    }
};
void RunSteps(FAutomationTestBase &Test, TFunction<bool(FSession &)> Step)
{
    auto State = MakeShared<FSession>();
    auto Tick = [&Test, Step = MoveTemp(Step), State]() {
        if (!State->Ready())
        {
            if (FPlatformTime::Seconds() - State->StartTime < 35)
                return false;
            Test.AddError(TEXT("PIE camera or optics components unavailable"));
            return true;
        }
        UWorld* World = State->Rig->GetWorld();
        if (World->GetTimeSeconds() < State->SampleAfter)
        {
            if (FPlatformTime::Seconds() < State->Deadline) return false;
            Test.AddError(FString::Printf(TEXT("PIE did not advance to next capture: worldTime=%.3f real=%.3f debugPause=%d paused=%d dilation=%.3f"),
                World->GetTimeSeconds(),World->GetRealTimeSeconds(),World->bDebugPauseExecution,World->IsPaused(),World->GetWorldSettings()->GetEffectiveTimeDilation()));
            State->View->SetFixedViewportSize(0, 0);
            return true;
        }
        if (!State->Step)
            State->Setup();
        const bool Done = Step(*State);
        if (Done)
        {
            State->View->SetFixedViewportSize(0, 0);
            return true;
        }
        ++State->Step;
        State->SampleAfter = World->GetTimeSeconds() + .35;
        State->Deadline = FPlatformTime::Seconds() + 12.;
        return false;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Tick));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
}
} // namespace
namespace
{
// Count the magenta reference patch on a row slightly above the reticle center.
int MarkerWidth(const FOpticsReadback &F)
{
    int Width = 0;
    for (int X = F.Size.X / 2 - F.Size.X / 6; X < F.Size.X / 2 + F.Size.X / 6; ++X)
    {
        const FColor C = F.Pixels[(F.Size.Y / 2 - 2) * F.Size.X + X];
        Width += C.R > C.G + 35 && C.B > C.G + 25 && C.R > 80;
    }
    return Width;
}
int ExteriorDifference(const FOpticsReadback &A, const FOpticsReadback &B)
{
    int Changing = 0;
    for (int Y = A.Size.Y / 8; Y < 7 * A.Size.Y / 8; Y += 4)
        for (int X = A.Size.X / 20; X < 19 * A.Size.X / 20; X += 4)
        {
            if (X > A.Size.X / 4 && X < 3 * A.Size.X / 4)
                continue;
            const auto C = A.Pixels[Y * A.Size.X + X], D = B.Pixels[Y * A.Size.X + X];
            if (FMath::Abs(int(C.R) - int(D.R)) + FMath::Abs(int(C.G) - int(D.G)) +
                    FMath::Abs(int(C.B) - int(D.B)) >
                12)
                ++Changing;
        }
    return Changing;
}
constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
} // namespace
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpticGate, "TitanExclusion.DualRenderOptics.CaptureLifecycle", Flags)
bool FOpticGate::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    RunSteps(*this, [this, Count = uint64(0)](FSession &S) mutable {
        auto &C = *S.Rig->Optics;
        switch (S.Step)
        {
        case 0:
            C.SetADSAlpha(0);
            Count = C.GetCaptureCount();
            return false;
        case 1:
            TestTrue(TEXT("Hip has no capture pass, tick or GPU target"),
                     Count == C.GetCaptureCount() && !C.IsComponentTickEnabled() && !C.Target && !C.Capture);
            S.Rig->Select(1);
            C.SetADSAlpha(1);
            return false;
        case 2:
            if (!TestNotNull(TEXT("ADS allocated capture"), C.Capture.Get()) ||
                !TestNotNull(TEXT("ADS allocated target"), C.Target.Get()))
                return true;
            TestEqual(TEXT("Default square target"), C.Target->SizeX, 512);
            TestEqual(TEXT("Default square target height"), C.Target->SizeY, 512);
            TestTrue(TEXT("ADS captures explicitly"), C.GetCaptureCount() > Count &&
                                                          !C.Capture->bCaptureEveryFrame &&
                                                          !C.Capture->bCaptureOnMovement);
            TestTrue(TEXT("4x aperture-adjusted angular width"),
                     FMath::IsNearlyEqual(C.Capture->FOVAngle,
                                          FMath::RadiansToDegrees(2.f * FMath::Atan(10.f / 32 / 4)), .12f));
            C.SetADSAlpha(0);
            Count = C.GetCaptureCount();
            return false;
        default:
            TestTrue(TEXT("Returning to hip releases capture and stops submitting frames"),
                     Count == C.GetCaptureCount() && !C.Capture && !C.Target);
            return true;
        }
    });
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpticZoom, "TitanExclusion.DualRenderOptics.MagnificationAndPeriphery", Flags)
bool FOpticZoom::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    RunSteps(*this, [this, Base = FOpticsReadback(), BaseWidth = 0](FSession &S) mutable {
        auto &R = *S.Rig;
        if (!S.Step)
        {
            R.Aperture->SetVisibility(false);
            R.Housing->SetVisibility(false);
            R.Optics->SetADSAlpha(0);
            return false;
        }
        FOpticsReadback Frame;
        if (!TestTrue(TEXT("Read PIE framebuffer"), Frame.Read(*S.View)))
            return true;
        int Width = MarkerWidth(Frame);
        if (S.Step == 1)
        {
            Base = Frame;
            BaseWidth = Width;
            TestTrue(TEXT("Visible 250m calibration patch"), Width >= 7);
            TestTrue(TEXT("Save wide view"), Frame.Save(TEXT("World1x")));
            R.Aperture->SetVisibility(true);
            R.Housing->SetVisibility(true);
            R.Select(0);
            R.Optics->SetADSAlpha(1);
            return false;
        }
        const int Zoom = S.Step == 2 ? 1 : S.Step == 3 ? 4 : 8;
        AddInfo(FString::Printf(
            TEXT("GPU marker main=%d px, nominal %dx lens=%d px, peripheral changed samples=%d"), BaseWidth,
            Zoom, Width, ExteriorDifference(Base, Frame)));
        TestTrue(TEXT("Measured marker magnification within pixel sampling tolerance"),
                 FMath::Abs(Width - BaseWidth * Zoom) <= 2 + 2 * Zoom);
        TestTrue(TEXT("Fixed exterior passes sampled pixel comparison"), ExteriorDifference(Base, Frame) < 10);
        TestTrue(TEXT("Main camera keeps 90-degree view"),
                 FMath::IsNearlyEqual(S.PC->PlayerCameraManager->GetFOVAngle(), 90.f));
        TestTrue(TEXT("Save lens framebuffer"), Frame.Save(*FString::Printf(TEXT("TruePiP%dx"), Zoom)));
        if (Zoom == 8)
            return true;
        R.Select(S.Step == 2 ? 1 : 2);
        return false;
    });
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpticEye, "TitanExclusion.DualRenderOptics.EyeboxRecovery", Flags)
bool FOpticEye::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    RunSteps(*this, [this, Base = FOpticsReadback()](FSession &S) mutable {
        auto &C = *S.Rig->Optics;
        if (S.Step == 0)
        {
            S.Rig->Select(1);
            C.SetADSAlpha(1);
            return false;
        }
        if (S.Step == 1)
        {
            if (!Base.Read(*S.View))
            {
                AddError(TEXT("Cannot read centered lens"));
                return true;
            }
            C.InjectEyeboxOffset(FVector2D(.65, .12));
            C.TickComponent(0, LEVELTICK_All, nullptr);
            C.SetComponentTickEnabled(false);
            TestTrue(TEXT("Injection moves eyebox"), C.GetEyeboxOffset().Size() > .6);
            return false;
        }
        if (S.Step == 2)
        {
            FOpticsReadback Moved;
            if (!Moved.Read(*S.View))
            {
                AddError(TEXT("Cannot read offset lens"));
                return true;
            }
            int Darkened = 0;
            for (int Y = Base.Size.Y / 2 - 64; Y < Base.Size.Y / 2 + 64; ++Y)
                for (int X = Base.Size.X / 2 - 135; X < Base.Size.X / 2 - 60; ++X)
                    Darkened +=
                        Luma(Base.Pixels[Y * Base.Size.X + X]) - Luma(Moved.Pixels[Y * Base.Size.X + X]) > 25;
            AddInfo(FString::Printf(TEXT("Injected offset darkened %d pixels in the left aperture sample"),
                                    Darkened));
            TestTrue(TEXT("Rendered vignette moves"), Darkened > 1200);
            TestTrue(TEXT("Save offset framebuffer"), Moved.Save(TEXT("EyeboxOffset4x")));
            C.SetComponentTickEnabled(true);
            return false;
        }
        if (C.GetEyeboxOffset().Size() > .012 && S.Step < 45)
            return false;
        TestTrue(TEXT("Eyebox returns to optical center without overshoot"),
                 C.GetEyeboxOffset().Size() <= .012);
        return true;
    });
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpticFallback, "TitanExclusion.DualRenderOptics.SinglePassFallback", Flags)
bool FOpticFallback::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    RunSteps(*this, [this, Count = uint64(0), TrueWidth = 0](FSession &S) mutable {
        auto &C = *S.Rig->Optics;
        if (!S.Step)
        {
            S.Rig->Select(1);
            C.SetADSAlpha(1);
            return false;
        }
        auto* Bound = S.Rig->Aperture->GetMaterial(0);
        auto* MID = Cast<UMaterialInstanceDynamic>(Bound);
        const auto Basis = MID ? MID->K2_GetVectorParameterValue(TEXT("Lens_Basis")) : FLinearColor::Black;
        AddInfo(FString::Printf(TEXT("Step %d time %.4f paused=%d tick=%d mode=%d count=%llu capture=%s eye=%s axis=%s aperture=%s material=%s basis=%s ADS=%.2f"),
            S.Step, S.Rig->GetWorld()->GetTimeSeconds(), S.Rig->GetWorld()->IsPaused(), C.IsComponentTickEnabled(), int(C.GetRenderMode()), C.GetCaptureCount(),
            *GetNameSafe(C.Capture), *S.PC->PlayerCameraManager->GetCameraLocation().ToString(), *S.PC->PlayerCameraManager->GetCameraRotation().ToString(),
            *S.Rig->Aperture->GetComponentLocation().ToString(), *GetNameSafe(Bound),*Basis.ToString(),MID?MID->K2_GetScalarParameterValue(TEXT("ADS_Alpha")):0.f));
        FOpticsReadback Img;
        if (!Img.Read(*S.View))
        {
            AddError(TEXT("Cannot read viewport"));
            return true;
        }
        if (S.Step == 1)
        {
            TrueWidth = MarkerWidth(Img);
            Count = C.GetCaptureCount();
            C.SetRenderMode(ETEOpticRenderMode::SinglePassFallback);
            return false;
        }
        if (S.Step == 2)
        {
            const int Width = MarkerWidth(Img);
            AddInfo(FString::Printf(TEXT("Fallback marker width=%d px, true capture=%d px"), Width, TrueWidth));
            TestTrue(TEXT("Screen-space fallback magnifies existing scene pixels"),
                     TrueWidth > 20 && FMath::Abs(Width - TrueWidth) < 10);
            TestTrue(TEXT("Fallback releases target and submits zero new capture passes"),
                     !C.Target && !C.Capture && Count == C.GetCaptureCount());
            TestTrue(TEXT("Save fallback framebuffer"), Img.Save(TEXT("Fallback4x")));
            C.SetADSAlpha(0);
            TestTrue(TEXT("Dormant fallback releases scene-color permutation"),
                     S.Rig->Aperture->GetMaterial(0)->GetName().Contains(TEXT("ACOG4x")) &&
                         !C.IsComponentTickEnabled());
            C.SetADSAlpha(1);
            C.SetRenderMode(ETEOpticRenderMode::TruePiP);
            return false;
        }
        TestTrue(TEXT("Returning to PiP recreates capture"),
                 C.Target && C.Capture && C.GetCaptureCount() > Count);
        return true;
    });
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpticGraph, "TitanExclusion.DualRenderOptics.FunctionReachability", Flags)
bool FOpticGraph::RunTest(const FString &)
{
    auto *Fn = LoadObject<UMaterialFunction>(
        nullptr, TEXT("/TEDualRenderOptics/Functions/MF_Optics_PiPScope_01.MF_Optics_PiPScope_01"));
    if (!TestNotNull(TEXT("Lens function"), Fn))
        return false;
    auto &Nodes = Fn->GetExpressionCollection().Expressions;
    TArray<UMaterialExpression *> Work;
    TSet<UMaterialExpression *> Seen;
    for (UMaterialExpression *Node : Nodes)
        if (Cast<UMaterialExpressionFunctionOutput>(Node))
            Work.Add(Node);
    while (!Work.IsEmpty())
    {
        auto *Node = Work.Pop();
        if (Seen.Contains(Node))
            continue;
        Seen.Add(Node);
        for (FExpressionInputIterator Input(Node); Input; ++Input)
            if (Input && Input->Expression)
                Work.Add(Input->Expression);
    }
    for (UMaterialExpression *N : Nodes)
        if (!Seen.Contains(N))
            AddInfo(TEXT("Unreachable: ") + GetNameSafe(N));
    AddInfo(FString::Printf(TEXT("Lens graph reachable=%d total=%d"), Seen.Num(), Nodes.Num()));
    return TestEqual(TEXT("Every expression reaches a function output"), Seen.Num(), Nodes.Num());
}
#endif
