# 04 · TEImpactFX 物理表面与池化碰撞反馈

一次阻挡命中携带接触位置、法线和物理材质。游戏层决定什么时候通知，子系统选择相应的贴花与 Niagara 外观。接入脚步时可复用相同的物理表面，使用独立 Footstep 设置。

```text
collision query (return physical material) -> FHitResult -> world's UTEImpactSubsystem
        -> exact PM -> unique surface type -> default rule
        -> Impact or Footstep -> decal ring / particle ring -> fade / reuse
```

## 七种标准表面

资源根为 `/TEImpactFX/PhysicalMaterials`。在 Static Mesh 的碰撞设置、组件 Phys Material Override 或相应材质槽中指定 PM，按目标资产的简单/复杂碰撞路径验证。UE 的物理表面注册位于主工程 `Config/DefaultEngine.ini`。

|SurfaceType|标准资产|可复测对象|
|---|---|---|
|1|PM_Surface_Concrete_01|混凝土地面|
|2|PM_Surface_Metal_01|金属道具|
|3|PM_Surface_Glass_01|玻璃隔板|
|4|PM_Surface_Wood_01|木地板|
|5|PM_Surface_Dirt_01|土质表面|
|6|PM_Surface_Water_01|水面，水系统复用同一 PM|
|7|PM_Surface_Flesh_01|角色碰撞体|

## API 与一次接入

|接口|契约|
|---|---|
|`UTEImpactConfigDataAsset::ResolveSurface`|优先匹配 PM 对象，其次按唯一同类 SurfaceType。未知或同类型有歧义时使用 DefaultRule。|
|`FTEImpactSurfaceRule`|区分 Impact 和 Footstep；bInheritEmptySlots 决定空槽是否从默认规则继承。|
|`FTEImpactFeedback`|DecalMaterial、SizeRangeCm、Lifetime、FadeOutDuration、Particles。尺寸是全宽厘米，生命周期含淡出段。|
|`UTEImpactSubsystem::SpawnImpactAtHit(Hit,Scale)`|使用本 World 的阻挡结果；Scale 必须有限且大于零。|
|`SpawnFootstepAtHit(Hit)`|从脚部接触系统传入同一种命中结果，进入 Footstep 通道。|

```cpp
#include "TEImpactSubsystem.h"
#include "Engine/World.h"

void PlayContact(UWorld& World, FVector Start, FVector End, bool bFootstep)
{
    FCollisionQueryParams Params;
    Params.bReturnPhysicalMaterial = true;
    FHitResult Hit;
    if (!World.LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)) return;
    if (auto* FX = World.GetSubsystem<UTEImpactSubsystem>())
    {
        if (bFootstep) FX->SpawnFootstepAtHit(Hit);
        else FX->SpawnImpactAtHit(Hit, 1.f);
    }
}
```

## 容量、验证操作与故障排查

`DA_Impact_Config_01` 绑定七个 PM。默认池容量为 128；贴花和粒子各有自己的循环游标。世界开始时预分配，使用后推进游标，达到容量则复用最老的槽。调小 Lifetime 或淡出持续时间可缩短可见叠加；高频事件下，池满会提前覆盖仍可见的旧效果。通过“并发可见事件数”决定容量，切勿只凭一次截图调整。

本插件随包提供 `PhysicalMaterials`、`Presets`。在编辑器打开任意测试地图并停止 PIE，通过 Session Frontend → Automation 搜索 `TitanExclusion.ImpactFX`。依次运行 `SevenSurfaceRoutes`、`EmptySlotsAndFootsteps`、`RingReuseAndFade`。没有专用演示地图或数字键。业务关卡可设置两个接触材质不同的平台，用同样的查询分别输出 Hit.PhysMaterial 路径。

|症状|定位方法|
|---|---|
|所有表面走同一规则|先确认返回物理材质，再核对碰撞查询的复杂度、组件 Override、注册的 SurfaceType 与 DA 键。|
|路由正确却没有图像|查看所选通道及回退材质，默认允许空槽安全静默。正式贴花需 Deferred Decal 父材质，接收面允许 Decals。|
|贴花提前消失|对比事件峰值与容量，再看 Lifetime 和淡出段；分别记贴花、粒子的游标。|
|跨关卡反馈异常|每次从命中所属 World 取子系统。Dedicated Server 跳过表现池。|

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
