#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "TEWeaponModularityBench.h"
#include "TEWeaponModularComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Editor.h"
#include "Tests/AutomationEditorCommon.h"
#include "Slate/SceneViewport.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
constexpr auto Flags=EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
using Slot=ETEAttachmentSlotType;
const TCHAR* MapPath=TEXT("/TEWeaponModularity/Maps/L_WeaponModularity_Showcase_01");
template<class T> T* Asset(const TCHAR* Dir,const TCHAR* Name)
{
    return LoadObject<T>(nullptr,*FString::Printf(TEXT("/TEWeaponModularity/%s/%s.%s"),Dir,Name,Name));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEAssemblyTest,"TitanExclusion.WeaponModularity.AssemblyTransaction",Flags)
bool FTEAssemblyTest::RunTest(const FString&)
{
    UWorld* W=GEditor->GetEditorWorldContext().World();
    FActorSpawnParameters Params;
    Params.ObjectFlags=RF_Transient;
    auto* Rig=W->SpawnActor<ATEWeaponModularityBench>(FVector(123,-97,314),FRotator(9,37,-8),Params);
    if (!TestNotNull(TEXT("test fixture"),Rig)) return false;
    auto* Base=Asset<UStaticMesh>(TEXT("Geometry"),TEXT("SM_Modular_Receiver_01"));
    Rig->Receiver->SetStaticMesh(Base);
    auto* A=Rig->Assembly.Get();
    auto* CQB=Asset<UTEWeaponBuildPresetDataAsset>(TEXT("Presets"),TEXT("DA_WeaponBuild_CQB_01"));
    auto* DMR=Asset<UTEWeaponBuildPresetDataAsset>(TEXT("Presets"),TEXT("DA_WeaponBuild_DMR_01"));
    if (!Base || !CQB || !DMR || !A->BindWeaponMesh(Rig->Receiver,Rig->IronSight))
    { AddError(TEXT("Missing production fixture or sockets")); Rig->Destroy(); return false; }
    const int32 Baseline=Rig->GetInstanceComponents().Num();
    int32 Signals=0;
    A->OnWeaponModularityUpdated.AddLambda([&Signals](const FTEAggregatedWeaponStats&){++Signals;});
    const FTransform Iron=A->GetActiveOpticEyeRelativeTransform();
    TestTrue(TEXT("install CQB"),A->ApplyBuildPreset(CQB));
    auto* First=A->GetAttachmentMesh(Slot::Optic);
    if (!TestNotNull(TEXT("holo mesh"),First)) { Rig->Destroy(); return false; }
    TWeakObjectPtr<UMeshComponent> Old=First;
    const auto VerifyEye=[&](UMeshComponent* Optic)
    {
        const FTransform Expected=Optic->GetSocketTransform(TEXT("Socket_OpticAim"));
        const FTransform Actual=A->GetActiveOpticEyeRelativeTransform()*Rig->Receiver->GetComponentTransform();
        const double Error=FVector::Distance(Expected.GetLocation(),Actual.GetLocation());
        AddInfo(FString::Printf(TEXT("Eye world error %.9f cm"),Error));
        TestTrue(TEXT("eye within 0.001 cm"),Error<.001);
        TestTrue(TEXT("eye orientation"),Actual.GetRotation().Equals(Expected.GetRotation(),1.e-6));
    };
    VerifyEye(First);
    const double FirstHeight=A->GetActiveOpticEyeRelativeTransform().GetLocation().Z;
    TestFalse(TEXT("iron hidden"),Rig->IronSight->IsVisible());
    TestTrue(TEXT("same build no-op"),A->ApplyBuildPreset(CQB));
    TestEqual(TEXT("one event for transaction"),Signals,1);
    auto* Grip=A->GetAttachmentMesh(Slot::Underbarrel);
    auto* Bad=DuplicateObject<UTEWeaponAttachmentDataAsset>(CQB->Attachments[0],GetTransientPackage());
    Bad->ExclusiveSlots.Add(Slot::Underbarrel);
    TestFalse(TEXT("reject mutually exclusive"),A->EquipAttachment(Bad));
    Bad->ExclusiveSlots.Empty(); Bad->EyeSocket=TEXT("MissingEye");
    const int32 BeforeFailure=Rig->GetInstanceComponents().Num();
    TestFalse(TEXT("rollback missing socket"),A->EquipAttachment(Bad));
    TestEqual(TEXT("rollback component count"),Rig->GetInstanceComponents().Num(),BeforeFailure);
    TestTrue(TEXT("rollback keeps sight"),A->GetAttachmentMesh(Slot::Optic)==First);
    TestTrue(TEXT("replace with DMR"),A->ApplyBuildPreset(DMR));
    auto* Second=A->GetAttachmentMesh(Slot::Optic);
    if (!TestNotNull(TEXT("scope mesh"),Second)){ Rig->Destroy(); return false; }
    VerifyEye(Second);
    TestTrue(TEXT("distinct eye heights"),FMath::Abs(FirstHeight-A->GetActiveOpticEyeRelativeTransform().GetLocation().Z)>0.1);
    TestFalse(TEXT("old mesh released"),Old.IsValid());
    TestTrue(TEXT("shared grip preserved"),A->GetAttachmentMesh(Slot::Underbarrel)==Grip && Grip);
    const auto& S=A->GetAggregatedStats();
    double V=1,H=1,Speed=1,Mob=1,Range=1;
    for (UTEWeaponAttachmentDataAsset* D : DMR->Attachments)
    {
        V*=D->Modifiers.VerticalRecoil; H*=D->Modifiers.HorizontalRecoil; Speed*=D->Modifiers.ADSSpeed;
        Mob*=D->Modifiers.Mobility; Range*=D->Modifiers.EffectiveRange;
    }
    TestTrue(TEXT("all axes multiply independently"),FMath::IsNearlyEqual(V,double(S.VerticalRecoil),1.e-6)
        && FMath::IsNearlyEqual(H,double(S.HorizontalRecoil),1.e-6) && FMath::IsNearlyEqual(Speed,double(S.ADSSpeed),1.e-6)
        && FMath::IsNearlyEqual(Mob,double(S.Mobility),1.e-6) && FMath::IsNearlyEqual(Range,double(S.EffectiveRange),1.e-6));
    const auto Muzzle=A->GetAttachmentMesh(Slot::Muzzle);
    TestTrue(TEXT("current muzzle socket"),Muzzle && (S.MuzzleRelative*Rig->Receiver->GetComponentTransform())
        .Equals(Muzzle->GetSocketTransform(TEXT("Socket_MuzzleExit")),.0001));
    TestTrue(TEXT("remove scope"),A->RemoveAttachment(Slot::Optic));
    TestTrue(TEXT("iron restored"),Rig->IronSight->IsVisible() && A->GetActiveOpticEyeRelativeTransform().Equals(Iron,1.e-6));
    TestTrue(TEXT("clear"),A->ClearAttachments());
    TestEqual(TEXT("no residual components"),Rig->GetInstanceComponents().Num(),Baseline);
    TestEqual(TEXT("no failure or no-op notifications"),Signals,4);
    Rig->Destroy();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEBenchPhotos,"TitanExclusion.WeaponModularity.BenchPhotos",Flags)
bool FTEBenchPhotos::RunTest(const FString&)
{
    if(GEditor->PlayWorld || GEditor->GetEditorWorldContext().World()->GetPackage()->GetName()!=MapPath)
    { AddError(TEXT("Open the modularity showcase and stop PIE")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    struct FState { int32 Index=0; bool bSelected=false; double Ready=0, Deadline=FPlatformTime::Seconds()+90; };
    auto S=MakeShared<FState>();
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,S]()
    {
        if (FPlatformTime::Seconds()>S->Deadline){AddError(TEXT("PIE viewport timed out")); return true;}
        UWorld* World=GEditor->PlayWorld;
        auto* PC=World ? World->GetFirstPlayerController() : nullptr;
        auto* Rig=PC ? Cast<ATEWeaponModularityBench>(PC->GetPawn()) : nullptr;
        auto* LP=PC ? PC->GetLocalPlayer() : nullptr;
        auto* V=LP && LP->ViewportClient ? LP->ViewportClient->GetGameViewport() : nullptr;
        if (!Rig || !V) return false;
        if (!S->bSelected)
        {
            V->SetFixedViewportSize(1440,810);
            if (!Rig->SelectBuild(S->Index)){AddError(TEXT("Build switch failed"));return true;}
            S->Ready=World->GetTimeSeconds()+1.0;
            S->bSelected=true;
            return false;
        }
        if (World->GetTimeSeconds()<S->Ready) return false;
        TArray<FColor> Pixels;
        const FIntPoint Size=V->GetSizeXY();
        if (!V->ReadPixels(Pixels) || Pixels.Num()!=Size.X*Size.Y) { AddError(TEXT("Viewport read failed"));return true; }
        for(auto& P:Pixels) P.A=255;
        TArray64<uint8> Bytes; FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Bytes);
        const FString Dir=FPaths::ProjectSavedDir()/TEXT("Reports/TEWeaponModularity");
        IFileManager::Get().MakeDirectory(*Dir,true);
        const TCHAR* Names[]={TEXT("Bare.png"),TEXT("CQB.png"),TEXT("DMR.png")};
        TestTrue(TEXT("Write viewport frame"),FFileHelper::SaveArrayToFile(Bytes,*(Dir/Names[S->Index])));
        S->bSelected=false;
        if (++S->Index<3) return false;
        V->SetFixedViewportSize(0,0);return true;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
