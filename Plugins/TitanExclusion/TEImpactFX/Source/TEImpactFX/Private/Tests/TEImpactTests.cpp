#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "TEImpactConfigDataAsset.h"
#include "TEImpactSubsystem.h"
#include "TEPooledImpactDecal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "TimerManager.h"
#include "UObject/UObjectHash.h"

namespace
{
constexpr auto Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

UTEImpactConfigDataAsset* LoadConfig()
{
    return LoadObject<UTEImpactConfigDataAsset>(nullptr, TEXT("/TEImpactFX/Presets/DA_Impact_Config_01.DA_Impact_Config_01"));
}

struct FImpactTestWorld
{
    UWorld* World;
    UTEImpactSubsystem* Subsystem;

    FImpactTestWorld()
    {
        UWorld::InitializationValues Init;
        Init.AllowAudioPlayback(false).CreateNavigation(false).CreateAISystem(false).SetTransactional(false);
        World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        Subsystem = World->GetSubsystem<UTEImpactSubsystem>();
        if (Subsystem) Subsystem->OnWorldBeginPlay(*World);
    }
    ~FImpactTestWorld()
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    }
};

FHitResult MakeHit(UPhysicalMaterial* Material = nullptr)
{
    FHitResult Hit;
    Hit.bBlockingHit = true;
    Hit.PhysMaterial = Material;
    Hit.ImpactNormal = FVector::UpVector;
    Hit.ImpactPoint = FVector(10, 20, 30);
    return Hit;
}

UMaterialInstanceDynamic* MakeTestDecal(UObject* Outer)
{
    return UMaterialInstanceDynamic::Create(UMaterial::GetDefaultMaterial(MD_DeferredDecal), Outer);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEImpactSurfaceTest, "TitanExclusion.ImpactFX.SevenSurfaceRoutes", Flags)
bool FTEImpactSurfaceTest::RunTest(const FString&)
{
    UTEImpactConfigDataAsset* Config = LoadConfig();
    if (!TestNotNull(TEXT("Shipped config loads"), Config)) return false;
    TestEqual(TEXT("Seven canonical material keys"), Config->SurfaceRules.Num(), 7);
    const TCHAR* Names[] = {TEXT("Concrete"), TEXT("Metal"), TEXT("Glass"), TEXT("Wood"), TEXT("Dirt"), TEXT("Water"), TEXT("Flesh")};
    const auto& Registrations = UPhysicsSettings::Get()->PhysicalSurfaces;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
    {
        const FName Name(Names[Index]);
        const EPhysicalSurface Type = static_cast<EPhysicalSurface>(Index + 1);
        const FString Path = FString::Printf(TEXT("/TEImpactFX/PhysicalMaterials/PM_Surface_%s_01.PM_Surface_%s_01"), Names[Index], Names[Index]);
        UPhysicalMaterial* PM = LoadObject<UPhysicalMaterial>(nullptr, *Path);
        if (!TestNotNull(Path, PM)) continue;
        TestTrue(TEXT("INI surface type and name agree"), Registrations.ContainsByPredicate([&](const FPhysicalSurfaceName& Entry)
        { return Entry.Type == Type && Entry.Name == Name; }));
        TestEqual(TEXT("Physical material surface type"), UPhysicalMaterial::DetermineSurfaceType(PM), Type);
        const FTEImpactSurfaceRule* Expected = Config->SurfaceRules.Find(PM);
        TestTrue(TEXT("Exact material route"), Expected && &Config->ResolveSurface(PM) == Expected);
        UPhysicalMaterial* Alias = NewObject<UPhysicalMaterial>();
        Alias->SurfaceType = Type;
        TestTrue(TEXT("Alternate material with same surface type"), &Config->ResolveSurface(Alias) == Expected);
    }
    TestTrue(TEXT("Missing material selects fallback"), &Config->ResolveSurface(nullptr) == &Config->DefaultRule);
    UPhysicalMaterial* Other = NewObject<UPhysicalMaterial>();
    Other->SurfaceType = SurfaceType8;
    TestTrue(TEXT("Unmapped surface selects fallback"), &Config->ResolveSurface(Other) == &Config->DefaultRule);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEImpactEmptyTest, "TitanExclusion.ImpactFX.EmptySlotsAndFootsteps", Flags)
bool FTEImpactEmptyTest::RunTest(const FString&)
{
    FImpactTestWorld Fixture;
    UTEImpactSubsystem* S = Fixture.Subsystem;
    if (!TestNotNull(TEXT("Game subsystem"), S) || !TestNotNull(TEXT("Default config"), S->Config.Get()) ||
        !TestEqual(TEXT("Prewarmed capacity"), S->Decals.Num(), 128)) return false;
    // Configure the transient copy only. Exercise both entry points for every shipped key.
    S->Config = DuplicateObject<UTEImpactConfigDataAsset>(S->Config, S);
    for (const auto& Pair : S->Config->SurfaceRules)
    {
        S->SpawnImpactAtHit(MakeHit(Pair.Key));
        S->SpawnFootstepAtHit(MakeHit(Pair.Key));
    }
    S->SpawnImpactAtHit(MakeHit());
    S->SpawnFootstepAtHit(MakeHit());
    TestEqual(TEXT("No empty decal checkout"), S->NextDecal, 0);
    TestEqual(TEXT("No empty particle checkout"), S->NextParticle, 0);
    UMaterialInstanceDynamic* Material = MakeTestDecal(S);
    S->Config->DefaultRule.Footstep.DecalMaterial = Material;
    auto It = S->Config->SurfaceRules.CreateIterator();
    if (!It) return false;
    const FHitResult Hit = MakeHit(It.Key());
    It.Value().bInheritEmptySlots = false;
    S->SpawnFootstepAtHit(Hit);
    TestEqual(TEXT("Explicitly silent surface"), S->NextDecal, 0);
    It.Value().bInheritEmptySlots = true;
    S->SpawnImpactAtHit(Hit);
    TestEqual(TEXT("Footstep fallback is separate from impact"), S->NextDecal, 0);
    S->SpawnFootstepAtHit(Hit);
    TestTrue(TEXT("Footstep selects fallback decal"), S->Decals[0]->GetDecalMaterial() == Material && S->Decals[0]->IsVisible());
    TestEqual(TEXT("No Niagara on decal-only contact"), S->NextParticle, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTEImpactPoolTest, "TitanExclusion.ImpactFX.RingReuseAndFade", Flags)
bool FTEImpactPoolTest::RunTest(const FString&)
{
    auto Fixture = MakeShared<FImpactTestWorld>();
    UTEImpactSubsystem* S = Fixture->Subsystem;
    if (!TestNotNull(TEXT("Game subsystem"), S) || !TestNotNull(TEXT("Shipped config"), S->Config.Get()) ||
        !TestEqual(TEXT("Default pool capacity"), S->Decals.Num(), 128)) return false;
    S->Config = NewObject<UTEImpactConfigDataAsset>(S);
    auto& Feedback = S->Config->DefaultRule.Impact;
    Feedback.DecalMaterial = MakeTestDecal(S);
    Feedback.SizeRangeCm = FVector2D(8, 8);
    Feedback.Lifetime = 0.06f;
    Feedback.FadeOutDuration = 0.02f;
    const auto Original = S->Decals;
    FHitResult Hit = MakeHit();
    for (int32 Index = 0; Index < 384; ++Index)
    {
        Hit.ImpactPoint.X = Index;
        S->SpawnImpactAtHit(Hit, 2.0f);
        const auto& Slot = S->Decals[Index % 128];
        TestTrue(TEXT("Ring slot selected and positioned"), Slot == Original[Index % 128] && Slot->GetComponentLocation().Equals(Hit.ImpactPoint));
    }
    Feedback.Lifetime = 1.0f;
    Feedback.FadeOutDuration = 0.25f;
    S->SpawnImpactAtHit(Hit, 2.0f);
    TestEqual(TEXT("385th hit wraps to slot zero"), S->NextDecal, 1);
    TestTrue(TEXT("Scaled width"), FMath::IsNearlyEqual(S->Decals[0]->DecalSize.Y, 8.0));
    TestTrue(TEXT("Native fade interval"), FMath::IsNearlyEqual(S->Decals[0]->GetFadeDuration(), 0.25f));
    TArray<UObject*> Objects;
    GetObjectsWithOuter(S, Objects, EGetObjectsFlags::None);
    TestEqual(TEXT("Exactly 128 owned decal objects after rollover"),
        Objects.FilterByPredicate([](UObject* O) { return O->IsA<UTEPooledImpactDecal>(); }).Num(), 128);
    CollectGarbage(RF_NoFlags);
    for (const auto& Slot : S->Decals) TestTrue(TEXT("Live after garbage collection"), IsValid(Slot) && Slot->IsRegistered() && Slot->IsVisible());
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Fixture, Step=0]() mutable
    {
        auto* Pool = Fixture->Subsystem;
        Fixture->World->GetTimerManager().Tick(0.1f);
        ++Step;
        if (Step == 4)
        {
            TestTrue(TEXT("Evicted timer cannot hide replacement"), Pool->Decals[0]->IsVisible());
            TestFalse(TEXT("Other expired slots returned"), Pool->Decals[1]->IsVisible());
        }
        if (Step < 15) return false;
        for (const auto& Slot : Pool->Decals) TestTrue(TEXT("Recycled, registered and hidden"), IsValid(Slot) && Slot->IsRegistered() && !Slot->IsVisible());
        Pool->SpawnImpactAtHit(MakeHit());
        TestTrue(TEXT("Expired component reused"), Pool->Decals[1]->IsVisible());
        return true;
    }));
    return true;
}

#endif

