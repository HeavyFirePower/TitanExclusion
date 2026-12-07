#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "RHIGPUReadback.h"
#include "TEWaterShowcase.h"
#include "TEWaterInteractionSubsystem.h"
#include "TEWaterComponents.h"
#include "TEWaterBodyActor.h"

namespace
{
TArray<float> ReadHeights(UTextureRenderTarget2D *Field)
{
    TArray<float> Result;
    const auto *Resource = Field->GameThread_GetRenderTargetResource();
    ENQUEUE_RENDER_COMMAND(TEReadWaterHeights)([&Result, Resource](FRHICommandListImmediate &Cmd) {
        FRHIGPUTextureReadback Copy(TEXT("Water automation heights"));
        Copy.EnqueueCopy(Cmd, Resource->GetRenderTargetTexture());
        Cmd.SubmitAndBlockUntilGPUIdle();

        int32 Pitch = 0;
        const FFloat16 *Values = static_cast<const FFloat16 *>(Copy.Lock(Pitch));
        if (Values && Pitch >= 512)
        {
            Result.SetNumUninitialized(512 * 512);
            for (int32 Y = 0; Y < 512; ++Y)
                for (int32 X = 0; X < 512; ++X)
                    Result[Y * 512 + X] = Values[(Y * Pitch + X) * 2].GetFloat();
        }
        Copy.Unlock();
    });
    FlushRenderingCommands();
    return Result;
}

void CheckOptics(FAutomationTestBase &Test, ATEWaterBodyActor *Water)
{
    auto *MID = Cast<UMaterialInstanceDynamic>(Water->Surface->GetMaterial(0));
    if (!Test.TestNotNull(TEXT("Runtime water material"), MID))
        return;
    UWorld *World = Water->GetWorld();
    auto *CaptureActor = World->SpawnActor<ASceneCapture2D>();
    auto *Camera = CaptureActor->GetCaptureComponent2D();
    auto *Target = NewObject<UTextureRenderTarget2D>(Camera);
    Target->InitCustomFormat(480, 270, PF_FloatRGBA, true);
    Target->UpdateResourceImmediate();
    Camera->TextureTarget = Target;
    Camera->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    Camera->bCaptureEveryFrame = false;
    Camera->bCaptureOnMovement = false;
    Camera->ShowFlags.SetTemporalAA(false);
    Camera->ShowFlags.SetMotionBlur(false);
    auto &Exposure = Camera->PostProcessSettings;
    Exposure.bOverride_AutoExposureMinBrightness = true;
    Exposure.bOverride_AutoExposureMaxBrightness = true;
    Exposure.AutoExposureMinBrightness = 12;
    Exposure.AutoExposureMaxBrightness = 12;
    Camera->ShowFlags.SetScreenSpaceReflections(false);
    const FVector Eye(-940, -430, 260);
    CaptureActor->SetActorLocationAndRotation(Eye, (FVector(-500, 60, -4) - Eye).Rotation());
    auto Sample = [&](float Caustics, float Foam) {
        MID->SetScalarParameterValue(TEXT("CausticStrength"), Caustics);
        MID->SetScalarParameterValue(TEXT("FoamStrength"), Foam);
        FlushRenderingCommands();
        Camera->CaptureScene();
        FlushRenderingCommands();
        TArray<FFloat16Color> Pixels;
        Target->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax));
        return Pixels;
    };
    auto Differences = [](const TArray<FFloat16Color> &A, const TArray<FFloat16Color> &B) {
        int32 Count = 0;
        if (A.Num() == B.Num())
            for (int32 I = 0; I < A.Num(); ++I)
            {
                const FLinearColor L = A[I].GetFloats(), R = B[I].GetFloats();
                if (FMath::Max3(FMath::Abs(L.R - R.R), FMath::Abs(L.G - R.G), FMath::Abs(L.B - R.B)) >
                    .02f * FMath::Max(.1f, FMath::Max3(L.R, L.G, L.B)))
                    ++Count;
            }
        return Count;
    };
    const float OriginalC = MID->K2_GetScalarParameterValue(TEXT("CausticStrength"));
    const float OriginalF = MID->K2_GetScalarParameterValue(TEXT("FoamStrength"));
    Sample(0, 0);
    auto Base = Sample(0, 0);
    auto Repeat = Sample(0, 0);
    const int32 Noise = Differences(Base, Repeat);
    const int32 FoamPixels = Differences(Base, Sample(0, 1.5));
    const FVector Shallows(-235, -520, 165);
    CaptureActor->SetActorLocationAndRotation(Shallows, (FVector(-63, -315, -38) - Shallows).Rotation());
    Sample(0, 0);
    const auto Bed = Sample(0, 0);
    const auto LitBed = Sample(3, 0);
    const int32 CausticPixels = Differences(Bed, LitBed);
    if (Bed.Num() == 480 * 270 && LitBed.Num() == Bed.Num())
    {
        const FLinearColor Mid = Bed[Bed.Num() / 2].GetFloats();
        Test.AddInfo(FString::Printf(TEXT("Scene-linear reference radiance %.2f %.2f %.2f"), Mid.R, Mid.G, Mid.B));
    }
    Test.AddInfo(FString::Printf(TEXT("480x270 capture. Repeat noise %d, caustic pixels %d, foam pixels %d"),
                                 Noise, CausticPixels, FoamPixels));
    Test.TestEqual(TEXT("Captured reference size"), Base.Num(), 480 * 270);
    Test.TestTrue(TEXT("Projected caustics affect the shallow bed"), CausticPixels > Noise + 30);
    Test.TestTrue(TEXT("Shoreline foam contributes to the rendered image"), FoamPixels > Noise + 30);
    MID->SetScalarParameterValue(TEXT("CausticStrength"), OriginalC);
    MID->SetScalarParameterValue(TEXT("FoamStrength"), OriginalF);
    CaptureActor->Destroy();
}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEWaterFunctionalTest, "TitanExclusion.Water.Showcase",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTEWaterFunctionalTest::RunTest(const FString &)
{
    UWorld *EditorWorld = GEditor->GetEditorWorldContext().World();
    if (!EditorWorld ||
        !EditorWorld->GetOutermost()->GetName().Equals(TEXT("/TEWaterSystem/Maps/L_Water_Showcase_01")) ||
        GEditor->PlayWorld)
    {
        AddError(TEXT("Open L_Water_Showcase_01 and stop PIE before running this integration test."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    auto Validate = [this]() {
        UWorld *W = GEditor->PlayWorld;
        if (!W || !W->HasBegunPlay())
            return false;
        auto *Sub = W->GetSubsystem<UTEWaterInteractionSubsystem>();
        if (!TestNotNull(TEXT("World ripple solver"), Sub) ||
            !TestTrue(TEXT("Allocated render targets"), Sub->EnsureFields()))
            return true;
        const FVector2D Origin(-1024, -1024);
        auto Seed = [&]() {
            Sub->Pending.Reset();
            Sub->Step(Origin + FVector2D(8000, 8000));
            Sub->Step(Origin);
            for (FVector2D Pixel : {FVector2D(200.5, 245.5), FVector2D(290.5, 260.5)})
                Sub->AddWaterRipple(FVector(Origin + Pixel * Sub->CellSize, 0), 9, 5);
            for (int32 I = 0; I < 10; ++I)
                Sub->Step(Origin);
        };
        Seed();
        Sub->Step(Origin);
        const auto Fixed = ReadHeights(Sub->GetHeightField());
        Seed();
        Sub->Step(Origin + FVector2D(32, 20));
        const auto Scrolled = ReadHeights(Sub->GetHeightField());
        if (TestEqual(TEXT("Read 512 squared RG16F cells"), Fixed.Num(), 512 * 512) &&
            TestEqual(TEXT("Read scrolled field"), Scrolled.Num(), Fixed.Num()))
        {
            float ShiftError = 0, PeakA = 0, PeakB = 0;
            for (int32 Y = 230; Y < 278; ++Y)
                for (int32 X = 185; X < 308; ++X)
                {
                    const float Value = Fixed[Y * 512 + X];
                    ShiftError = FMath::Max(ShiftError, FMath::Abs(Value - Scrolled[(Y - 5) * 512 + X - 8]));
                    const auto InRing = [&](int32 A, int32 B) {
                        const int32 R = (X - A) * (X - A) + (Y - B) * (Y - B);
                        return R >= 25 && R <= 100;
                    };
                    if (InRing(200, 245))
                        PeakA = FMath::Max(PeakA, FMath::Abs(Value));
                    if (InRing(290, 260))
                        PeakB = FMath::Max(PeakB, FMath::Abs(Value));
                }
            AddInfo(FString::Printf(TEXT("Independent annuli %.4f / %.4f cm, scrolling error %.5f cm"), PeakA,
                                    PeakB, ShiftError));
            TestTrue(TEXT("Both localized impulses propagate beyond injection radius"),
                     PeakA > .05f && PeakB > .05f);
            TestTrue(TEXT("Separated waves leave an undisturbed midpoint"),
                     FMath::Abs(Fixed[252 * 512 + 245]) < .001f);
            TestTrue(TEXT("Scrolling preserves world-space wave positions"), ShiftError < .001f);
        }
        TActorIterator<ATEWaterBodyActor> Bodies(W);
        auto *Body = Bodies ? *Bodies : nullptr;
        auto *PC = W->GetFirstPlayerController();
        auto *Character = PC ? Cast<ATEWaterShowcaseCharacter>(PC->GetPawn()) : nullptr;
        if (!TestNotNull(TEXT("Native showcase water body"), Body) ||
            !TestNotNull(TEXT("Playable showcase character"), Character))
            return true;
        CheckOptics(*this, Body);
        FVector N;
        float H;
        const FVector XY(1300, -180, 0);
        TestTrue(TEXT("Depth query below the surface"), Body->GetWaterSurfaceHeightAndNormalAt(XY, H, N) &&
                                                            N.IsNormalized() &&
                                                            Body->IsPointInWater(FVector(XY.X, XY.Y, H - 10)));
        TestFalse(TEXT("Outside water volume"), Body->IsPointInWater(FVector(90000, 90000, -1)));
        auto *Bridge = Character->FindComponentByClass<UTEMovementWaterBridgeComponent>();
        auto *Lens = Character->FindComponentByClass<UTEWaterCameraComponent>();
        if (!TestNotNull(TEXT("Character bridge"), Bridge) || !TestNotNull(TEXT("Camera immersion"), Lens))
            return true;
        auto *Move = Character->GetCharacterMovement();
        const double Half = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        auto SetDepth = [&](double Fraction) {
            Character->SetActorLocation(FVector(XY.X, XY.Y, H + Half - 2 * Half * Fraction), false, nullptr,
                                        ETeleportType::TeleportPhysics);
            Bridge->TickComponent(.12f, LEVELTICK_All, nullptr);
        };
        SetDepth(-.3);
        float DrySpeed = Move->MaxWalkSpeed;
        TArray<bool> Stow;
        auto StowHandle = Bridge->OnStowWeaponChanged.AddLambda([&](bool B) { Stow.Add(B); });
        SetDepth(.2);
        TestTrue(TEXT("Shallow wading and speed reduction"),
                 Bridge->DepthState == ETEWaterDepth::ShallowWading && Move->MaxWalkSpeed < DrySpeed);
        const float ShallowSpeed = Move->MaxWalkSpeed;
        SetDepth(.65);
        TestTrue(TEXT("Deep wading slows movement further"),
                 Bridge->DepthState == ETEWaterDepth::DeepWading && Move->MaxWalkSpeed < ShallowSpeed);
        const float OxygenBefore = Bridge->Oxygen;
        SetDepth(1.4);
        TestTrue(TEXT("Swimming owns native water physics"), Bridge->DepthState == ETEWaterDepth::Swimming &&
                                                                 Move->IsSwimming() &&
                                                                 Move->GetPhysicsVolume() == Body);
        TestTrue(TEXT("Diving consumes oxygen"), Bridge->Oxygen < OxygenBefore);
        SetDepth(.77);
        TestTrue(TEXT("Swim entry hysteresis"), Bridge->DepthState == ETEWaterDepth::Swimming);
        SetDepth(-.3);
        TestTrue(TEXT("Dry exit restores speed, oxygen and physics"),
                 Bridge->DepthState == ETEWaterDepth::Dry && !Move->IsSwimming() &&
                     FMath::IsNearlyEqual(Move->MaxWalkSpeed, DrySpeed) &&
                     FMath::IsNearlyEqual(Bridge->Oxygen, 1.f));
        TestTrue(TEXT("Stow and un-stow callbacks"), Stow.Num() == 2 && Stow[0] && !Stow[1]);
        Bridge->OnStowWeaponChanged.Remove(StowHandle);
        Lens->UpdateAt(FVector(XY.X, XY.Y, H + 30), 1);
        int32 Changes = 0;
        auto AudioHandle = Lens->OnCameraSubmergedChanged.AddLambda([&](bool) { ++Changes; });
        Lens->UpdateAt(FVector(XY.X, XY.Y, H + 6), 1);
        TestTrue(TEXT("Near-plane waterline transition"),
                 Lens->ImmersionBlend > .1f && Lens->ImmersionBlend < .95f && !Lens->bSubmerged);
        Lens->UpdateAt(FVector(XY.X, XY.Y, H - 30), 1);
        TestTrue(TEXT("Immersed camera"), Lens->bSubmerged && Lens->ImmersionBlend > .99f);
        Lens->UpdateAt(FVector(XY.X, XY.Y, H + 30), 1);
        TestTrue(TEXT("Camera surfaces, fires audio enter and exit"),
                 !Lens->bSubmerged && Lens->ImmersionBlend < .01f && Changes == 2);
        Lens->OnCameraSubmergedChanged.Remove(AudioHandle);
        TActorIterator<ATEWaterFloat> Floats(W);
        if (TestTrue(TEXT("Floating reference body"), bool(Floats)))
        {
            auto *Marker = *Floats;
            Marker->SetActorLocation(FVector(1300, 0, -110), false, nullptr, ETeleportType::TeleportPhysics);
            Marker->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
            auto *Pontoons = Marker->FindComponentByClass<UTEWaterBuoyancyComponent>();
            Pontoons->TickComponent(.016f, LEVELTICK_All, nullptr);
            TestTrue(TEXT("Four submerged pontoons"),
                     Pontoons->SamplePoints.Num() == 4 && Pontoons->ImmersedFraction > .99f);
        }
        return true;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Validate));
    auto Rise = [this, Start = FPlatformTime::Seconds(), Frames = 0]() mutable {
        if (++Frames < 3)
            return false;
        if (GEditor->PlayWorld)
        {
            TActorIterator<ATEWaterFloat> Floats(GEditor->PlayWorld);
            if (Floats && (*Floats)->GetActorLocation().Z > -108)
                return true;
        }
        if (FPlatformTime::Seconds() - Start > 12)
        {
            AddError(TEXT("Displaced buoy did not rise under Chaos physics"));
            return true;
        }
        return false;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Rise));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
