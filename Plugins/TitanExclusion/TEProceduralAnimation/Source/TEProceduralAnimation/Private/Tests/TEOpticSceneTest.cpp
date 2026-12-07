#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
#include "TEWeaponProceduralComponent.h"
#include "TEProceduralShowcase.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Editor.h"
#include "ImageUtils.h"
#include "Slate/SceneViewport.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
bool CaptureReview(FViewport& Viewport,const TCHAR* Name)
{
    const FIntPoint Size=Viewport.GetSizeXY();
    TArray<FColor> Pixels;
    if (Size.X<=0 || Size.Y<=0 || !Viewport.ReadPixels(Pixels) || Pixels.Num()!=Size.X*Size.Y) return false;
    for(auto& P:Pixels) P.A=255;
    TArray64<uint8> Bytes;
    FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Bytes);
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Reports/TEProceduralAnimation");
    IFileManager::Get().MakeDirectory(*Dir,true);
    return FFileHelper::SaveArrayToFile(Bytes,*(Dir/(FString(Name)+TEXT(".png"))));
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEOpticSceneTest,"TitanExclusion.ProceduralAnimation.SightAlignment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTEOpticSceneTest::RunTest(const FString&)
{
    if(GEditor->PlayWorld || GEditor->GetEditorWorldContext().World()->GetOutermost()->GetName()!=TEXT("/TEProceduralAnimation/Maps/L_ProcAnim_Showcase_01"))
    {
        AddError(TEXT("Open L_ProcAnim_Showcase_01 and stop PIE before running the scene test."));return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    auto Validate=[this,Stage=0,Wait=0,Start=FPlatformTime::Seconds()]() mutable
    {
        UWorld* W=GEditor->PlayWorld;
        auto* PC=W ? W->GetFirstPlayerController() : nullptr;
        auto* Rig=PC ? Cast<ATEProceduralShowcase>(PC->GetPawn()) : nullptr;
        auto* Client=PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->ViewportClient.Get() : nullptr;
        if (!Rig || !Client || !Client->Viewport)
        {
            if(FPlatformTime::Seconds()-Start<30) return false;
            AddError(TEXT("PIE did not possess the saved review rig"));return true;
        }
        if (Wait>0) { --Wait;return false; }
        auto* Comp=Rig->Animation.Get();
        auto* Mesh=Rig->ReferenceBody.Get();
        const auto Camera=[Rig](){return Rig->Camera->GetComponentTransform();};
        auto Check=[&](const FString& Label,const FTransform& Eye,bool OnAxis)
        {
            const FTransform Cam=Camera();
            const FVector Delta=Eye.GetLocation()-Cam.GetLocation(),Dir=Cam.GetUnitAxis(EAxis::X),Optic=Eye.GetUnitAxis(EAxis::X);
            const double Axial=FVector::DotProduct(Delta,Dir);
            const double Offset=(Delta-Dir*Axial).Size();
            const double Angle=FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Dir,Optic).Size(),FVector::DotProduct(Dir,Optic)));
            AddInfo(FString::Printf(TEXT("%s: perpendicular %.10f cm; angular %.10f deg; axial %.5f cm; ADS %.6f"),*Label,Offset,Angle,Axial,Comp->GetADSAlpha()));
            TestTrue(Label,OnAxis ? (Offset<.01 && Angle<.001 && Axial>0 && Comp->GetADSAlpha()==1) : Offset>1.);
        };
        if(Stage==0)
        {
            if (auto* Scene = Client->GetGameViewport()) Scene->SetFixedViewportSize(1280,720);
            Rig->SetActorTickEnabled(false); Comp->SetComponentTickEnabled(false);
            if(!TestTrue(TEXT("Both actual mesh sockets exist"),Mesh->DoesSocketExist(TEXT("Socket_OpticAim")) && Mesh->DoesSocketExist(TEXT("Socket_OpticAimHigh")))) return true;
            const FTransform Low=Mesh->GetSocketTransform(TEXT("Socket_OpticAim"),RTS_Component),High=Mesh->GetSocketTransform(TEXT("Socket_OpticAimHigh"),RTS_Component);
            TestTrue(TEXT("Second socket has different height, translation and orientation"), FMath::Abs(High.GetLocation().Z-Low.GetLocation().Z)>4. && High.GetRotation().AngularDistance(Low.GetRotation())>.02);
            Rig->SelectOptic(false); Comp->SetADSState(false);Comp->AdvanceSimulation(.5,{});Comp->UpdateRigPose(Camera());
            Check(TEXT("Hip"),Mesh->GetSocketTransform(Comp->OpticSocketName),false);
        }
        else if(Stage==1)
        {
            TestTrue(TEXT("Hip frame saved"),CaptureReview(*Client->Viewport,TEXT("Hip")));
            Comp->SetADSState(true);Comp->AdvanceSimulation(.05,{});TestTrue(TEXT("ADS is continuous"),Comp->GetADSAlpha()>0. && Comp->GetADSAlpha()<1.);
            Comp->AdvanceSimulation(2.,{});Comp->UpdateRigPose(Camera());
            Check(TEXT("Low socket"),Mesh->GetSocketTransform(Comp->OpticSocketName),true);
        }
        else if(Stage==2)
        {
            TestTrue(TEXT("Low optic frame saved"),CaptureReview(*Client->Viewport,TEXT("ADSLow")));
            Rig->SelectOptic(true);Comp->UpdateRigPose(Camera());
            Check(TEXT("High socket, same frame"),Mesh->GetSocketTransform(Comp->OpticSocketName),true);
            TestTrue(TEXT("Visible aperture matches mesh socket"),Rig->Aperture->GetComponentLocation().Equals(Mesh->GetSocketLocation(Comp->OpticSocketName),1.e-6));
        }
        else
        {
            TestTrue(TEXT("High optic frame saved"),CaptureReview(*Client->Viewport,TEXT("ADSHigh")));
            Rig->SetActorLocationAndRotation(FVector(30010,-28750,485),FRotator(-22,157,13));
            for(int I=0;I<10;++I){Comp->TriggerRecoilImpulse();Comp->AdvanceSimulation(.1,{});}
            Comp->UpdateRigPose(Camera());
            Check(TEXT("Moving camera with ten impulses"),Mesh->GetSocketTransform(Comp->OpticSocketName),true);
            const FTransform Replacement(FRotator(12,28,-15),FVector(-3,2,13));
            Comp->SetOpticSocketTransform(Replacement);Comp->UpdateRigPose(Camera());
            Check(TEXT("Runtime replacement transform"),Replacement*Mesh->GetComponentTransform(),true);
            Comp->SetOpticSocketName(TEXT("MissingSocket"));
            Comp->UpdateRigPose(Camera());
            TestTrue(TEXT("Missing socket yields a valid free pose"),Comp->FinalProceduralTransform.IsValid());
            Comp->SetADSState(false);Comp->AdvanceSimulation(2.,{});Comp->UpdateRigPose(Camera());
            TestTrue(TEXT("Releasing ADS returns to free pose"),Comp->GetADSAlpha()==0.);
            if (auto* Scene = Client->GetGameViewport()) Scene->SetFixedViewportSize(0,0);
            return true;
        }
        ++Stage;Wait=7;return false;
    };
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(Validate));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
