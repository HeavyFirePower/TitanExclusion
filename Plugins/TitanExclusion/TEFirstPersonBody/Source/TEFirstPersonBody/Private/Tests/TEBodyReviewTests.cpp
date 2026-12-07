#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "TEFirstPersonBodyComponent.h"
#include "TEFirstPersonBodyDataAsset.h"
#include "TEBodyShowcase.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Editor.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "Slate/SceneViewport.h"

namespace
{
struct FBodyReadback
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
        const FString Dir = FPaths::ProjectSavedDir() / TEXT("Reports/TEFirstPersonBody");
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
                                  TEXT("/TEFirstPersonBody/Maps/L_FirstPersonBody_Showcase_01"))
    {
        Test.AddError(TEXT("Open the body showcase map with PIE stopped."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    return true;
}
struct FSession
{
    ATEBodyShowcase *Rig = nullptr;
    APlayerController *PC = nullptr;
    FSceneViewport *View = nullptr;
    int Step = 0, Wait = 0;
    double StartTime = FPlatformTime::Seconds();
    TArray<TPair<IConsoleVariable *, float>> SavedCVars;
    ~FSession()
    {
        for (const auto &Old : SavedCVars)
            Old.Key->SetWithCurrentPriority(Old.Value);
    }
    bool Ready()
    {
        UWorld *World = GEditor->PlayWorld;
        PC = World ? World->GetFirstPlayerController() : nullptr;
        Rig = PC ? Cast<ATEBodyShowcase>(PC->GetPawn()) : nullptr;
        auto *Local = PC ? PC->GetLocalPlayer() : nullptr;
        View = Local && Local->ViewportClient ? Local->ViewportClient->GetGameViewport() : nullptr;
        return Rig && View && Rig->Body && Rig->Body->Body3PMesh;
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
                SavedCVars.Emplace(V, V->GetFloat());
                V->SetWithCurrentPriority(Pair.Value);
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
            Test.AddError(TEXT("PIE camera or body layers unavailable"));
            return true;
        }
        if (State->Wait > 0)
        {
            --State->Wait;
            return false;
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
        State->Wait = 12;
        return false;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Tick));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
}
} // namespace
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyFlags, "TitanExclusion.FirstPersonBody.OwnershipAndPose",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBodyFlags::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    RunSteps(*this, [this, First = FVector::ZeroVector](FSession &S) mutable {
        auto &R = *S.Rig;
        auto &C = *R.Body;
        auto *Full = R.FullMesh.Get();
        auto *Lower = R.LegMesh.Get();
        auto *Arms = R.ArmMesh.Get();
        auto *Anim = Cast<UTEBodyReviewPose>(Full->GetAnimInstance());
        if (!TestNotNull(TEXT("Native source pose"), Anim))
            return true;
        if (S.Step == 0)
        {
            TestTrue(TEXT("Automatically identifies possessed local pawn"),
                     R.IsLocallyControlled() && R.IsPlayerControlled());
            TestTrue(TEXT("1P layers are owner-only, visible and shadowless"),
                     Arms->bOnlyOwnerSee && Lower->bOnlyOwnerSee && !Arms->bOwnerNoSee && !Lower->bOwnerNoSee &&
                         Arms->GetVisibleFlag() && Lower->GetVisibleFlag() && !Arms->CastShadow &&
                         !Lower->CastShadow && !Arms->bCastHiddenShadow && !Lower->bCastHiddenShadow);
            TestTrue(TEXT("Local full mesh has hidden dynamic shadow"),
                     Full->bOwnerNoSee && !Full->bOnlyOwnerSee && Full->CastShadow && Full->bCastHiddenShadow &&
                         Full->bCastDynamicShadow);
            TestTrue(TEXT("Bad bind does not replace valid layers"),
                     !C.BindMeshes(Arms, Arms, Full) && C.LowerBody1PMesh == Lower);
            TestTrue(TEXT("Lower owns its independent bone mask"),
                     Lower->IsBoneHiddenByName(TEXT("spine_03")) && Lower->IsBoneHiddenByName(TEXT("head")) &&
                         !Full->IsBoneHiddenByName(TEXT("head")) && !Lower->IsBoneHiddenByName(TEXT("foot_l")));
            First = Full->GetSocketTransform(TEXT("foot_l"), RTS_Component).GetLocation();
            Anim->Stride = .95f;
        }
        else if (S.Step == 1)
        {
            const auto A = Full->GetSocketTransform(TEXT("foot_l"), RTS_Component),
                       B = Lower->GetSocketTransform(TEXT("foot_l"), RTS_Component);
            const double Moved = (A.GetTranslation() - First).Size(),
                         Error = (A.GetTranslation() - B.GetTranslation()).Size();
            AddInfo(
                FString::Printf(TEXT("Pose: source foot displacement %.6f cm, copy error %.9f cm"), Moved, Error));
            TestTrue(TEXT("Animated hidden source drives lower bones"),
                     Moved > .5 && Error < .001 && A.GetRotation().AngularDistance(B.GetRotation()) < 1.e-4);
            C.SetShadowCastingEnabled(false);
            TestTrue(TEXT("Disable full shadow at runtime"),
                     !Full->CastShadow && !Full->bCastHiddenShadow && !Full->bCastDynamicShadow);
            C.SetIsLocallyControlled(false);
            C.SetShadowCastingEnabled(true);
            TestTrue(TEXT("Remote gets complete visible full mesh and zero visible 1P meshes"),
                     !Full->bOwnerNoSee && Full->GetVisibleFlag() && Full->CastShadow && !Arms->GetVisibleFlag() &&
                         !Lower->GetVisibleFlag() && !Full->IsBoneHiddenByName(TEXT("spine_03")));
            Anim->Stride = 0;
            C.UsePawnLocalControl();
            C.UsePresetShadowSetting();
            TestTrue(TEXT("Automatic ownership restores local flags"),
                     Full->bOwnerNoSee && Full->bCastHiddenShadow && Lower->GetVisibleFlag());
            return true;
        }
        return false;
    });
    return true;
}

namespace
{
void MeasureLower(FAutomationTestBase &Test, FSession &S, const TCHAR *Label)
{
    auto *Lower = S.Rig->LegMesh.Get();
    auto *Mesh = Lower->GetSkeletalMeshAsset();
    auto *Render = Mesh ? Mesh->GetResourceForRendering() : nullptr;
    if (!Render || Render->LODRenderData.IsEmpty())
    {
        Test.AddError(TEXT("Missing skeletal LOD"));
        return;
    }
    const auto &Lod = Render->LODRenderData[0];
    auto *Weights = Lower->GetSkinWeightBuffer(0);
    if (!Weights)
    {
        Test.AddError(TEXT("Missing skin weights"));
        return;
    }
    TArray<FMatrix44f> Matrices;
    Lower->GetCurrentRefToLocalMatrices(Matrices, 0);
    const auto &Ref = Mesh->GetRefSkeleton();
    const int Upper = Ref.FindBoneIndex(TEXT("spine_03"));
    TBitArray<> IsUpper(false, Lod.GetNumVertices());
    FVector Eye;
    FRotator Rot;
    S.PC->GetPlayerViewPoint(Eye, Rot);
    const auto Size = S.View->GetSizeXY();
    double Min = DBL_MAX, Margin = DBL_MAX;
    int Active = 0, Outside = 0, LeftBoot = 0, RightBoot = 0, VisibleUpper = 0;
    for (uint32 I = 0; I < Lod.GetNumVertices(); ++I)
    {
        int32 Section, Local;
        Lod.GetSectionFromVertexIndex(I, Section, Local);
        const auto &BoneMap = Lod.RenderSections[Section].BoneMap;
        const int Bone = BoneMap[Weights->GetBoneIndex(I, 0)];
        IsUpper[I] = Bone == Upper || Ref.BoneIsChildOf(Bone, Upper);
        FVector3f Pos = USkinnedMeshComponent::GetSkinnedVertexPosition(Lower, I, Lod, *Weights, Matrices);
        if (IsUpper[I])
        {
            if (!Lower->IsBoneHidden(Bone))
                ++VisibleUpper;
            continue;
        }
        const FVector World = Lower->GetComponentTransform().TransformPosition(FVector(Pos));
        if (!Lower->IsMaterialSectionShown(Lod.RenderSections[Section].MaterialIndex, 0))
            continue;
        ++Active;
        const FName N = Ref.GetBoneName(Bone);
        LeftBoot += N == TEXT("foot_l") || N == TEXT("ball_l");
        RightBoot += N == TEXT("foot_r") || N == TEXT("ball_r");
        Min = FMath::Min(Min, FVector::DotProduct(World - Eye, Rot.Vector()));
        FVector2D Screen;
        if (!S.PC->ProjectWorldLocationToScreen(World, Screen, true))
        {
            ++Outside;
            continue;
        }
        const double Edge =
            FMath::Min(FMath::Min(Screen.X, Screen.Y), FMath::Min(Size.X - Screen.X, Size.Y - Screen.Y));
        Margin = FMath::Min(Edge, Margin);
        Outside += Edge < 0;
    }
    int UpperTriangles = 0;
    const auto *Index = Lod.MultiSizeIndexContainer.GetIndexBuffer();
    for (const auto &Section : Lod.RenderSections)
        for (uint32 K = 0; K < Section.NumTriangles; ++K)
        {
            uint32 O = Section.BaseIndex + 3 * K;
            auto A = Index->Get(O), B = Index->Get(O + 1), C = Index->Get(O + 2);
            if (IsUpper[A] && IsUpper[B] && IsUpper[C])
            {
                ++UpperTriangles;
            }
        }
    const auto NearOverride = S.PC->PlayerCameraManager->GetCameraCacheView().PerspectiveNearClipPlane;
    const double Near = NearOverride > 0 ? NearOverride : GNearClippingPlane;
    Test.AddInfo(FString::Printf(
        TEXT("%s: pitch %.2f; retraction %.4f cm; vertices %d; boots L/R %d/%d; outside %d; minDepth %.4f cm; "
             "near %.4f cm; edge %.2f px; hiddenUpper %d triangles; visible upper weights %d"),
        Label, Rot.Pitch, S.Rig->Body->GetRetractionCm(), Active, LeftBoot, RightBoot, Outside, Min, Near, Margin,
        UpperTriangles, VisibleUpper));
    auto *Arms = S.Rig->ArmMesh.Get();
    const auto &ArmLod = Arms->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
    auto *ArmWeights = Arms->GetSkinWeightBuffer(0);
    TArray<FMatrix44f> ArmMatrices;
    Arms->GetCurrentRefToLocalMatrices(ArmMatrices, 0);
    double ArmMin = DBL_MAX;
    for (uint32 I = 0; I < ArmLod.GetNumVertices(); ++I)
    {
        const auto P = USkinnedMeshComponent::GetSkinnedVertexPosition(Arms, I, ArmLod, *ArmWeights, ArmMatrices);
        ArmMin = FMath::Min(
            ArmMin,
            FVector::DotProduct(Arms->GetComponentTransform().TransformPosition(FVector(P)) - Eye, Rot.Vector()));
    }
    Test.AddInfo(FString::Printf(TEXT("Arms: %u vertices, minDepth %.4f cm"), ArmLod.GetNumVertices(), ArmMin));
    Test.TestTrue(TEXT("Visible arm geometry also clears the near plane"), ArmMin > Near);
    Test.TestTrue(TEXT("All lower vertices fit the viewport and clear the real near plane"),
                  FMath::IsNearlyEqual(Rot.Pitch, -85., .01) && Active > 500 && LeftBoot > 100 &&
                      RightBoot > 100 && Min > Near + .1 && Outside == 0);
    Test.TestTrue(TEXT("All upper-weighted vertices have a hidden source bone"),
                  UpperTriangles > 300 && VisibleUpper == 0);
}
} // namespace
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyFrustum, "TitanExclusion.FirstPersonBody.LookDownFrustum",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBodyFrustum::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    struct FControls
    {
        FBodyReadback Heavy, Masked;
    };
    auto Frames = MakeShared<FControls>();
    RunSteps(*this, [this, Frames](FSession &S) {
        auto &R = *S.Rig;
        auto &C = *R.Body;
        auto *Lower = R.LegMesh.Get();
        const auto Toggle = [&](FName Name, bool Show) {
            const int Id = Lower->GetMaterialIndex(Name);
            if (!TestTrue(*FString::Printf(TEXT("Real material slot %s"), *Name.ToString()), Id != INDEX_NONE))
                return;
            const auto &Sections =
                Lower->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].RenderSections;
            for (int I = 0; I < Sections.Num(); ++I)
                if (Sections[I].MaterialIndex == Id)
                    Lower->ShowMaterialSection(Id, I, Show, 0);
        };
        auto Diff = [&](const FBodyReadback &Base) {
            FBodyReadback Other;
            if (!Other.Read(*S.View) || Other.Pixels.Num() != Base.Pixels.Num())
                return -1;
            int32 N = 0;
            for (int I = 0; I < Base.Pixels.Num(); ++I)
                N += FMath::Abs(Luma(Base.Pixels[I]) - Luma(Other.Pixels[I])) > 8;
            return N;
        };
        if (S.Step == 0)
        {
            R.SetReviewView(0);
            C.Preset = R.Tactical;
            C.UpdateForPitch(-85, 2);
            return false;
        }
        if (S.Step == 1 || S.Step == 2)
        {
            MeasureLower(*this, S, S.Step == 1 ? TEXT("Tactical") : TEXT("Heavy"));
            FBodyReadback F;
            TestTrue(TEXT("Owner camera frame saved"),
                     F.Read(*S.View) && F.Save(S.Step == 1 ? TEXT("LookDown") : TEXT("LookDownHeavy")));
            if (S.Step == 2)
            {
                Frames->Heavy = MoveTemp(F);
                Toggle(TEXT("BootLeft"), false);
                return false;
            }
            const double Old = C.GetRetractionCm();
            C.Preset = R.Heavy;
            C.UpdateForPitch(-85, .005);
            TestTrue(TEXT("Profile change interpolates"),
                     C.GetRetractionCm() > Old && C.GetRetractionCm() < R.Heavy->MaxRetractionCm);
            C.UpdateForPitch(-85, 2);
            return false;
        }
        if (S.Step == 3 || S.Step == 4)
        {
            const int N = Diff(Frames->Heavy);
            const FName Side = S.Step == 3 ? TEXT("BootLeft") : TEXT("BootRight");
            AddInfo(FString::Printf(TEXT("Visible %s: %d camera pixels"), *Side.ToString(), N));
            TestTrue(TEXT("Boot is actually drawn in the down-facing owner view"), N > 100);
            Toggle(Side, true);
            if (S.Step == 3)
            {
                Toggle(TEXT("BootRight"), false);
                return false;
            }
            // Outside viewpoint makes an unmasked chest/head visible as a strong positive control.
            R.SetReviewView(2);
            C.SetIsLocallyControlled(true);
            C.SetShadowCastingEnabled(false);
            C.UpdateForPitch(R.Camera->GetComponentRotation().Pitch, 2.);
            C.SetComponentTickEnabled(false);
            S.PC->HiddenPrimitiveComponents.AddUnique(R.ArmMesh.Get());
            return false;
        }
        if (S.Step == 5)
        {
            TestTrue(TEXT("Owner-masked full-mesh control"), Frames->Masked.Read(*S.View));
            Toggle(TEXT("UpperShell"), false);
            return false;
        }
        if (S.Step == 6)
        {
            const int Count = Diff(Frames->Masked);
            AddInfo(FString::Printf(TEXT("Upper shell after bone masking: %d changed camera pixels"), Count));
            TestTrue(TEXT("Masked upper shell contributes no visible area"), Count >= 0 && Count < 10);
            Toggle(TEXT("UpperShell"), true);
            C.SetComponentTickEnabled(false);
            Lower->UnHideBoneByName(TEXT("spine_03"));
            return false;
        }
        const int Positive = Diff(Frames->Masked);
        AddInfo(FString::Printf(TEXT("Unmasked upper positive control: %d camera pixels"), Positive));
        TestTrue(TEXT("The same upper shell is visible with its bone mask removed"), Positive > 500);
        S.PC->HiddenPrimitiveComponents.Remove(R.ArmMesh.Get());
        return true;
    });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyShadows, "TitanExclusion.FirstPersonBody.ShadowAndRemote",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBodyShadows::RunTest(const FString &)
{
    if (!Start(*this))
        return false;
    struct FShadowFrames
    {
        FBodyReadback On, Off, Remote;
    };
    auto Frames = MakeShared<FShadowFrames>();
    RunSteps(*this, [this, Frames](FSession &S) {
        auto &R = *S.Rig;
        auto &C = *R.Body;
        auto *Full = R.FullMesh.Get();
        static const FName Bones[] = {TEXT("head"),       TEXT("backpack"), TEXT("upperarm_l"),
                                      TEXT("upperarm_r"), TEXT("thigh_l"),  TEXT("thigh_r")};
        if (S.Step == 0)
        {
            R.SetReviewView(1);
            // Isolate the receiving floor for the differential. The production 3P caster remains owner-hidden.
            S.PC->HiddenPrimitiveComponents.AddUnique(R.ArmMesh.Get());
            S.PC->HiddenPrimitiveComponents.AddUnique(R.LegMesh.Get());
            C.SetShadowCastingEnabled(true);
        }
        else if (S.Step == 1)
        {
            TestTrue(TEXT("Full owner-hidden shadow frame saved"),
                     Frames->On.Read(*S.View) && Frames->On.Save(TEXT("GroundShadow")));
            C.SetShadowCastingEnabled(false);
        }
        else if (S.Step == 2)
        {
            TestTrue(TEXT("Same-camera no-shadow control saved"),
                     Frames->Off.Read(*S.View) && Frames->Off.Save(TEXT("GroundNoShadow")));
            if (Frames->Off.Pixels.Num() != Frames->On.Pixels.Num())
            {
                AddError(TEXT("Mismatched controls"));
                return true;
            }
            int32 Count = 0;
            for (int I = 0; I < Frames->Off.Pixels.Num(); ++I)
                Count += (Luma(Frames->Off.Pixels[I]) - Luma(Frames->On.Pixels[I])) > 12;
            AddInfo(FString::Printf(TEXT("Whole ground silhouette: %d pixels"), Count));
            TestTrue(TEXT("Measured full dynamic silhouette"), Count > 1500);
            C.SetShadowCastingEnabled(true);
            Full->HideBoneByName(Bones[0], PBO_None);
        }
        else if (S.Step < 9)
        {
            const int Id = S.Step - 3;
            FBodyReadback Partial;
            if (!Partial.Read(*S.View) || Partial.Pixels.Num() != Frames->On.Pixels.Num())
            {
                AddError(TEXT("Missing body-part readback"));
                return true;
            }
            int32 Count = 0;
            for (int32 I = 0; I < Partial.Pixels.Num(); ++I)
            {
                const int On = Luma(Frames->On.Pixels[I]);
                if (Luma(Frames->Off.Pixels[I]) - On > 12 && Luma(Partial.Pixels[I]) - On > 10)
                    ++Count;
            }
            AddInfo(FString::Printf(TEXT("Shadow part %s: %d receiver pixels"), *Bones[Id].ToString(), Count));
            TestTrue(*FString::Printf(TEXT("Independent shadow contribution from %s"), *Bones[Id].ToString()),
                     Count > 30);
            Full->UnHideBoneByName(Bones[Id]);
            if (Id < 5)
                Full->HideBoneByName(Bones[Id + 1], PBO_None);
            else
            {
                S.PC->HiddenPrimitiveComponents.Remove(R.LegMesh.Get());
                S.PC->HiddenPrimitiveComponents.Remove(R.ArmMesh.Get());
                R.SetReviewView(2);
            }
        }
        else if (S.Step == 9)
        {
            TestTrue(TEXT("Remote full-body frame saved"),
                     Frames->Remote.Read(*S.View) && Frames->Remote.Save(TEXT("RemoteBody")));
            C.SetShadowCastingEnabled(false);
        }
        else if (S.Step == 10)
        {
            if (!Frames->Remote.Read(*S.View))
            {
                AddError(TEXT("Missing remote geometry control"));
                return true;
            }
            S.PC->HiddenPrimitiveComponents.AddUnique(Full);
        }
        else
        {
            FBodyReadback Empty;
            if (!Empty.Read(*S.View) || Empty.Pixels.Num() != Frames->Remote.Pixels.Num())
            {
                AddError(TEXT("Missing remote empty control"));
                return true;
            }
            int32 Count = 0;
            for (int I = 0; I < Empty.Pixels.Num(); ++I)
                Count += FMath::Abs(Luma(Empty.Pixels[I]) - Luma(Frames->Remote.Pixels[I])) > 12;
            AddInfo(FString::Printf(TEXT("Remote geometry: %d pixels with shadows disabled"), Count));
            TestTrue(TEXT("Remote body rasterizes"), Count > 2000);
            S.PC->HiddenPrimitiveComponents.Remove(Full);
            return true;
        }
        return false;
    });
    return true;
}
#endif
