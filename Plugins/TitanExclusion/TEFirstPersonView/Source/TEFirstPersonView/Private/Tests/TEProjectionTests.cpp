#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "TEFirstPersonViewSubsystem.h"
#include "TEFirstPersonViewComponent.h"
#include "TEFirstPersonReviewRig.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "SceneView.h"

namespace
{
constexpr int32 Width = 640, Height = 360;
struct FSilhouette
{
    TBitArray<> Visible;
    int32 Count = 0;
    float Nearest = BIG_NUMBER, Farthest = 0;
};
FSilhouette ReadDepth(USceneCaptureComponent2D *Capture, AActor *Subject, AActor *Wall, bool IncludeWall,
                      float Fov)
{
    Capture->ClearShowOnlyComponents();
    Capture->ShowOnlyActorComponents(Subject);
    if (IncludeWall)
        Capture->ShowOnlyActorComponents(Wall);
    Capture->FOVAngle = Fov;
    Capture->CaptureScene();
    FlushRenderingCommands();
    TArray<FFloat16Color> Depth;
    Capture->TextureTarget->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(
        Depth, FReadSurfaceDataFlags(RCM_MinMax));
    FSilhouette Out;
    Out.Visible.Init(false, Depth.Num());
    for (int32 I = 0; I < Depth.Num(); ++I)
    {
        const float Z = Depth[I].R.GetFloat();
        // This planar wall spans the entire frame at exactly 15 cm forward depth.
        if (Z > 0 && Z < (IncludeWall ? 14.95f : 200.f))
        {
            Out.Visible[I] = true;
            ++Out.Count;
            Out.Nearest = FMath::Min(Out.Nearest, Z);
            Out.Farthest = FMath::Max(Out.Farthest, Z);
        }
    }
    return Out;
}
float Overlap(const FSilhouette &A, const FSilhouette &B)
{
    if (A.Visible.Num() != B.Visible.Num())
        return 0;
    int32 Both = 0, Either = 0;
    for (int32 I = 0; I < A.Visible.Num(); ++I)
    {
        Both += A.Visible[I] && B.Visible[I];
        Either += A.Visible[I] || B.Visible[I];
    }
    return Either ? float(Both) / Either : 0;
}
} // namespace
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEProjectionTest, "TitanExclusion.FirstPersonView.NearWall",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTEProjectionTest::RunTest(const FString &)
{
    if (GEditor->PlayWorld || !GEditor->GetEditorWorldContext().World()->GetOutermost()->GetName().Equals(
                                  TEXT("/TEFirstPersonView/Maps/L_FirstPersonView_Showcase_01")))
    {
        AddError(TEXT("Open L_FirstPersonView_Showcase_01 and stop PIE before running the test."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    auto Validate = [this, Start = FPlatformTime::Seconds()]() {
        UWorld *W = GEditor->PlayWorld;
        APlayerController *PC = W ? W->GetFirstPlayerController() : nullptr;
        auto *Rig = PC ? Cast<ATEFirstPersonReviewRig>(PC->GetPawn()) : nullptr;
        if (!Rig || !PC->GetLocalPlayer() || !PC->GetLocalPlayer()->ViewportClient ||
            !PC->GetLocalPlayer()->ViewportClient->Viewport)
        {
            if (FPlatformTime::Seconds() - Start < 25)
                return false;
            AddError(TEXT("The showcase pawn or PIE viewport failed to initialize"));
            return true;
        }
        AActor *Wall = nullptr;
        for (TActorIterator<AActor> It(W); It; ++It)
            if (It->ActorHasTag(TEXT("FirstPersonReferenceWall")))
            {
                Wall = *It;
                break;
            }
        if (!TestNotNull(TEXT("Tagged reference wall"), Wall))
            return true;
        const FVector Eye = Rig->Camera->GetComponentLocation();
        const FRotator Rot = Rig->Camera->GetComponentRotation();
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ViewmodelWallTest), false, Rig);
        TestTrue(TEXT("Wall face 15 cm from camera"),
                 W->LineTraceSingleByChannel(Hit, Eye, Eye + Rot.Vector() * 130, ECC_Visibility, Query) &&
                     Hit.GetActor() == Wall && FMath::IsNearlyEqual(Hit.Distance, 15.f, .05f));
        auto *Sub = W->GetSubsystem<UTEFirstPersonViewSubsystem>();
        auto *Local = PC->GetLocalPlayer();
        auto *VC = Local->ViewportClient.Get();
        FSceneViewFamilyContext Family(
            FSceneViewFamily::ConstructionValues(VC->Viewport, W->Scene, VC->EngineShowFlags));
        FVector ViewPos;
        FRotator ViewRot;
        FSceneView *View = Local->CalcSceneView(&Family, ViewPos, ViewRot, VC->Viewport);
        if (!TestNotNull(TEXT("Active game projection"), View))
            return true;
        const float ScreenFOV =
            FMath::RadiansToDegrees(2. * FMath::Atan(1. / View->ViewMatrices.GetViewToClip().M[0][0]));
        TestTrue(TEXT("Effective horizontal FOV equals 105 degrees"), FMath::IsNearlyEqual(ScreenFOV, 105.f, .1f));
        auto *Actor = W->SpawnActor<ASceneCapture2D>(Eye, Rot);
        auto *C = Actor->GetCaptureComponent2D();
        C->bCaptureEveryFrame = false;
        C->bCaptureOnMovement = false;
        C->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        C->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
        auto *Texture = NewObject<UTextureRenderTarget2D>(C);
        Texture->InitCustomFormat(Width, Height, PF_FloatRGBA, true);
        Texture->UpdateResourceImmediate(true);
        C->TextureTarget = Texture;
        C->ShowFlags.SetTemporalAA(false);
        Rig->Projection->bProjectionEnabled = false;
        Sub->UpdateFromView(*View);
        const auto Reference = ReadDepth(C, Rig, Wall, false, 55);
        const auto Wide = ReadDepth(C, Rig, Wall, false, 105);
        const auto Clipped = ReadDepth(C, Rig, Wall, true, 105);
        Rig->Projection->bProjectionEnabled = true;
        Sub->UpdateFromView(*View);
        const auto Fixed = ReadDepth(C, Rig, Wall, false, 105);
        const auto WallOn = ReadDepth(C, Rig, Wall, true, 105);
        const float IoU = Overlap(Reference, Fixed);
        AddInfo(FString::Printf(TEXT("Wall %.3f cm; world %.2f deg. Pixels reference55=%d wide105=%d clipped=%d "
                                     "projected=%d atWall=%d. IoU=%.6f raster depth=[%.4f,%.4f] cm"),
                                Hit.Distance, ScreenFOV, Reference.Count, Wide.Count, Clipped.Count, Fixed.Count,
                                WallOn.Count, IoU, Fixed.Nearest, Fixed.Farthest));
        TestEqual(TEXT("Depth target dimensions"), Fixed.Visible.Num(), Width * Height);
        TestTrue(TEXT("Visible optical calibration gauge"), Reference.Count > 2500);
        TestTrue(TEXT("Wide world FOV reduces apparent area"), Wide.Count < Reference.Count && Overlap(Wide, Reference) < .9f);
        TestTrue(TEXT("Unprotected geometry is occluded at 15 cm"), Clipped.Count < Wide.Count * .85f);
        TestTrue(TEXT("Projected outline matches unobstructed 55 degree reference"), IoU > .98f);
        TestTrue(TEXT("Every projected sample is between the near plane and wall"),
                 Fixed.Nearest > View->NearClippingDistance && Fixed.Farthest < 14.96f);
        TestTrue(TEXT("Wall occludes zero projected pixels"),
                 Fixed.Count == WallOn.Count && Overlap(Fixed, WallOn) > .99999f);
        Rig->Projection->SetADSTransitionAlpha(1, 8);
        Rig->Projection->TickComponent(.1f, LEVELTICK_All, nullptr);
        TestTrue(TEXT("Continuous ADS transition"),
                 Rig->Projection->GetWeaponFOV() > 38 && Rig->Projection->GetWeaponFOV() < 55);
        Rig->Projection->SetADSTransitionAlpha(1, 0);
        TestTrue(TEXT("ADS endpoint is 38 degrees"), FMath::IsNearlyEqual(Rig->Projection->GetWeaponFOV(), 38.f));
        Sub->UpdateFromView(*View);
        const auto Aim = ReadDepth(C, Rig, Wall, true, 105);
        FTEViewProjectionOverride Off;
        Off.bEnabled = false;
        Sub->SetGlobalOverride(Off);
        Sub->UpdateFromView(*View);
        const auto Disabled = ReadDepth(C, Rig, Wall, false, 38);
        TestTrue(TEXT("ADS outline matches the 38 degree camera"), Overlap(Aim, Disabled) > .98f);
        Sub->ClearGlobalOverride();
        Rig->Projection->SetADSTransitionAlpha(0, 0);
        Sub->UpdateFromView(*View);
        Actor->Destroy();
        return true;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Validate));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
