# 10 · TEWeaponModularity 模块化装配与跨插件接入

改装台是一张使用本地白模、显示插槽和原生数据资产的 PIE 验证关卡。游戏角色可复用同一个装配组件，提供自己的根网格、相机、动画组件和镜片组件。属性倍率是游戏配置的无量纲数值。

```text
attachment DA / build DA -> proposed slot map -> validate -> stage meshes
                                | fail -> discard staged; retain old assembly
                                v
                      commit -> aggregate factors + root-relative sockets
                             +-> animation eye -> ADS pose
                             +-> optical plane + preset -> lens MID
                             +-> OnWeaponModularityUpdated -> gameplay / UI
```

## 配置七个槽位

|ETEAttachmentSlotType|验证件或挂接点|建模检查|
|---|---|---|
|Optic|OpticHolo1x、OpticScope4x|附属件提供 Socket_OpticAim；独立镜片网格与 LensSocket 配套。|
|Muzzle|MuzzleBrake、Suppressor|需要改变显示出口时设置 MuzzleSocket。|
|Barrel|参考根上的 Mount_Barrel|无 Muzzle 槽的覆盖时，可提供次优先级出口。|
|Underbarrel|VerticalGrip|更换整套方案可保留同一个已挂的配件组件。|
|Magazine|ExtendedMag|拆除后从组件树移除，根对象的基准造型由美术负责。|
|Stock|参考根上的 Mount_Stock|支持挂接静态或骨骼网格；发布示例未配置此槽的配件 DA。|
|TacticalSide|参考根上的 Mount_TacticalSide|业务 DA 指定具体插槽，可在 ExclusiveSlots 声明互斥关系。|

`UTEWeaponAttachmentDataAsset` 中 StaticMesh 与 SkeletalMesh 二选一。根组件需要 `Socket_IronAim` 与 `Socket_MuzzleExit`，实际挂接名由 MountSocket 指定。`bReplacesIronSight` 只控制默认机瞄部件的显示；根网格应把可隐藏的照门做成独立组件。DA 引用标准显示资产，配置本身为原生 UDataAsset。

## API、乘法和事务

|入口|行为|
|---|---|
|`BindWeaponMesh(Root,IronVisual)`|核对 Owner 和根插槽，缓存机瞄原来的可见状态，建立初始值。|
|`EquipAttachment / RemoveAttachment / ApplyBuildPreset / ClearAttachments`|单槽替换、卸载、整套替换或清空；返回 bool。整套 DA 内同槽重复、缺插槽、互斥、非法倍率会被拒绝。|
|`GetAggregatedStats`|返回 VerticalRecoil、HorizontalRecoil、ADSSpeed、Mobility、EffectiveRange，另含眼点与出口两项根相对变换。|
|`GetActiveOpticEyeRelativeTransform / GetEffectiveMuzzleRelativeTransform`|读实时组件插槽并换算到武器根空间。眼点回退至机瞄，出口按 Muzzle、Barrel、根的顺序取值。|
|`BindViewSystems / OnWeaponModularityUpdated`|前者在提交后推送眼点和镜片配置；后者使业务收到一次完整结果。重复应用同一套成功但不重复通知。|

每次重新从 1 开始，按固定槽序逐项相乘。例如两个游戏配件给同一字段 0.9 与 0.8，装上后得 0.72，拆除第一个后重新算得 0.8。生命周期不累乘旧结果。当前高低镜片的眼点均可用 `EyeRelative * RootWorld` 还原为世界变换。装配事件在变更时生成快照；运行时骨骼若继续独立驱动眼点，逐帧需求可直接调用 getter。

## 独立改装台与复测

打开 `/TEWeaponModularity/Maps/L_WeaponModularity_Showcase_01`，进入 PIE 后点击游戏视口使其获得焦点。数字键 1 为裸枪，2 为 CQB（Holo1x、Brake、Grip），3 为 DMR（Scope4x、Suppressor、Grip、ExtendedMag）。按 2→3→1，看两档镜座、共享握把与最后恢复的默认机瞄。编辑器未进入 PIE 时可在 Content Browser 查看各 DA。测试程序固定相同视角、光照与曝光。

停止 PIE，在 Automation 搜索 `TitanExclusion.WeaponModularity`。`AssemblyTransaction` 在旋转和平移后的根上检查眼点、方向、属性、回退、失败回滚与组件残留；`BenchPhotos` 从 PIE 游戏视口拍摄三套配置。验收要求两种眼点误差均小于 0.001 cm，记录原始读数。

## 可编译的业务组件示例

将以下头文件和源文件放在业务 Runtime 模块中。在其 `Build.cs` 的 PrivateDependencyModuleNames 中加入 `TEWeaponModularity`、`TEProceduralAnimation`、`TEDualRenderOptics`；业务插件还应在 .uplugin 声明使用的项目插件。示例以本地玩家为显示端。由持有角色在 Possess 完成、相机和网格已注册后调用 Connect，所有组件对象由角色或其装备持有。换装输入调用 Apply，按下/放开 ADS 调用 Aim。示例读取聚合机动性供业务消费；游戏基础速度等数值由业务层决定。

**DisplayRigBridge.h**

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DisplayRigBridge.generated.h"

class UCameraComponent;
class UMeshComponent;
class APlayerController;
class UTEWeaponModularComponent;
class UTEWeaponProceduralComponent;
class UTEScopeOpticComponent;
class UTEWeaponBuildPresetDataAsset;
struct FTEAggregatedWeaponStats;

UCLASS()
class UDisplayRigBridge : public UActorComponent
{
    GENERATED_BODY()
public:
    UDisplayRigBridge();
    bool Connect(UTEWeaponModularComponent* InBuild,
        UTEWeaponProceduralComponent* InMotion, UTEScopeOpticComponent* InLens,
        UMeshComponent* RootMesh, USceneComponent* Iron, UCameraComponent* Camera,
        APlayerController* LocalPC, bool bProjected);
    bool Apply(const UTEWeaponBuildPresetDataAsset* Preset);
    void Aim(bool bAiming);
    float MobilityMultiplier = 1.f;
protected:
    void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;
    void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void Disconnect();
    void ReadStats(const FTEAggregatedWeaponStats& S);
    UPROPERTY(Transient) TObjectPtr<UTEWeaponModularComponent> Build;
    UPROPERTY(Transient) TObjectPtr<UTEWeaponProceduralComponent> Motion;
    UPROPERTY(Transient) TObjectPtr<UTEScopeOpticComponent> Lens;
    FDelegateHandle Changed;
};
```

**DisplayRigBridge.cpp**

```cpp
#include "DisplayRigBridge.h"
#include "TEWeaponModularComponent.h"
#include "TEWeaponProceduralComponent.h"
#include "TEScopeOpticComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "GameFramework/PlayerController.h"

UDisplayRigBridge::UDisplayRigBridge()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}
bool UDisplayRigBridge::Connect(UTEWeaponModularComponent* InBuild,
    UTEWeaponProceduralComponent* InMotion, UTEScopeOpticComponent* InLens,
    UMeshComponent* RootMesh, USceneComponent* Iron, UCameraComponent* Camera,
    APlayerController* LocalPC, bool bProjected)
{
    if (!InBuild || !InMotion || !InLens || !Camera || !LocalPC ||
        !LocalPC->IsLocalController() || !InBuild->BindWeaponMesh(RootMesh, Iron))
        return false;
    Disconnect();
    Build = InBuild;
    Motion = InMotion;
    Lens = InLens;
    Motion->BindViewRig(RootMesh, Camera);
    Build->BindViewSystems(Motion, Lens, LocalPC, bProjected);
    Changed = Build->OnWeaponModularityUpdated.AddUObject(this, &UDisplayRigBridge::ReadStats);
    ReadStats(Build->GetAggregatedStats());
    AddTickPrerequisiteComponent(Motion);
    Lens->AddTickPrerequisiteComponent(this);
    SetComponentTickEnabled(true);
    return true;
}
void UDisplayRigBridge::ReadStats(const FTEAggregatedWeaponStats& S)
{
    MobilityMultiplier = S.Mobility;
}
bool UDisplayRigBridge::Apply(const UTEWeaponBuildPresetDataAsset* Preset)
{
    return Build && Build->ApplyBuildPreset(Preset);
}
void UDisplayRigBridge::Aim(bool bAiming)
{
    if (Motion) Motion->SetADSState(bAiming);
}
void UDisplayRigBridge::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt, Type, Tick);
    if (Motion && Lens) Lens->SetADSAlpha(Motion->GetADSAlpha());
}
void UDisplayRigBridge::Disconnect()
{
    SetComponentTickEnabled(false);
    if (Build)
    {
        Build->OnWeaponModularityUpdated.Remove(Changed);
        Build->BindViewSystems(nullptr, nullptr, nullptr);
    }
    if (Lens) Lens->RemoveTickPrerequisiteComponent(this);
    if (Motion) RemoveTickPrerequisiteComponent(Motion);
    Changed.Reset();
    Build = nullptr;
    Motion = nullptr;
    Lens = nullptr;
}
void UDisplayRigBridge::EndPlay(const EEndPlayReason::Type Reason)
{
    Disconnect();
    Super::EndPlay(Reason);
}
```

业务控制器可将同一 ADS 权重送给独立 FOV 组件。已在业务组件中桥接时，将相机绑定或 `SetOpticSocketTransform` 交给唯一的所有者，避免每帧覆盖刚换上的眼点。

## 常见问题

|现象|排查顺序|
|---|---|
|按键后仍是上套配置|先看 Apply 返回值，检查重复槽、ExclusiveSlots、根网格的 MountSocket、眼点与镜片子插槽。失败保留旧配置。|
|裸枪没有机械照门|检查传入的 IronVisual 和绑定前可见性，确认机瞄网格与额外配件属于同一 Owner。|
|退出后仍有镜片捕获|核对绑定对象、EndPlay 及委托清理；打开镜片组件状态检查 ADSAlpha 和捕获资源。|
|眼点数值看起来偏移整把武器的位置|同时打印 EyeRelative、RootWorld 和真实插槽 World；对比同一空间，核对轴向后再检查动画。|
|联机另一端没有同步换装|装配 API 操作调用端的组件；业务层复制所选配置或槽状态，在目标端应用，局部光学绑定留给本地玩家。|

Win64 Development 隔离宿主已编译并链接本页示例。可在源码对照接口和用例。[装配组件头文件](../../../Plugins/TitanExclusion/TEWeaponModularity/Source/TEWeaponModularity/Public/TEWeaponModularComponent.h) · [自动化测试](../../../Plugins/TitanExclusion/TEWeaponModularity/Source/TEWeaponModularity/Private/Tests/TEWeaponModularityTests.cpp)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
