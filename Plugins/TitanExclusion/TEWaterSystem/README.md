# TEWaterSystem

《泰坦禁区》UE 5.8 水系统。模块类型为 Runtime，支持 D3D12 / SM6。水面母材质为 `M_Master_SubstrateWater_01`。

## 验证关卡

打开 `/TEWaterSystem/Maps/L_Water_Showcase_01` 并开始 PIE。沿缓坡向水库前进可以连续经历浅水、齐胸涉水与游泳。WASD 移动，鼠标转向，游泳时空格上浮、左 Ctrl 下潜。左键点击可见水面可以注入局部涟漪。橙色测量浮标使用 Chaos 刚体与四个浮力采样点。

## 接入关卡和角色

- 放置 `ATEWaterBodyActor`。Dimensions 使用厘米，原点在静水面中央，Z 为向下的水深。GridSegments 控制每边细分数。FlowVelocity 使用世界 XY 坐标，单位为厘米每秒。WaveAmplitude 使用厘米。SurfaceMaterial 可选湖面、河流或雨水洼三个实例。浅水洼宜调低几何波幅，河流宜设置水流方向和速度。
- 玩家角色安装 `UTEMovementWaterBridgeComponent`。组件通过胶囊浸水比例切换四档水位，游泳进入阈值为 80%，退出阈值为 75%。游戏可监听 OnWaterDepthChanged、OnStowWeaponChanged 和 OnOxygenChanged。角色通过现有 CharacterMovement 执行移动。
- 在拥有 CameraComponent 的相机或角色上安装 `UTEWaterCameraComponent`。组件向该相机绑定水下后处理，按视线估算水中光程、吸收和雾散射。在水面附近分像素处理水线。音频系统监听 OnCameraSubmergedChanged。
- 对浮动物体启用根 PrimitiveComponent 的物理模拟，并安装 `UTEWaterBuoyancyComponent`。SamplePoints 使用组件局部厘米坐标。DisplacedVolumeM3 表示所有采样点合计的最大排水量，单位为立方米。组件在每个采样点施加阿基米德浮力与相对水流的阻力。
- `GetWaterSurfaceHeightAndNormalAt` 使用与网格相同的顶点波和三角形插值返回几何水面。水体边界及底面判断使用 `IsPointInWater`。GPU 涟漪和微风浪影响光学法线。需要获得水面物理材质的可见性射线应设置 `FCollisionQueryParams::bReturnPhysicalMaterial`。

```cpp
#include "TEWaterInteractionSubsystem.h"

if (auto* Water = GetWorld()->GetSubsystem<UTEWaterInteractionSubsystem>())
{
    Water->AddWaterRipple(WorldLocation, 22.f, 4.f);
}
```

半径与扰动强度以厘米为单位。每个世界维护两张 512 × 512 RG16F 纹理，固定 60 Hz 波动求解，网格间距 4 cm，可视交互范围为 20.48 m × 20.48 m。窗口按格点跟随首个本地玩家或编辑器透视视口。每步接收至多 32 个扰动，积压上限 256 个。每帧最多四次补步。图形资源按世界隔离，Dedicated Server 跳过 GPU 求解。

## 渲染与项目依赖

水面使用原生 Substrate Single Layer Water BSDF 接入 Front Material。水深来自去除水面的场景深度与水面像素深度之差。这个深度差与全局距离场共同控制岸边泡沫。水底焦散通过重建水底世界坐标进行两组动画投影。水下临界角约为 48.6°。动态涟漪通过瞬态纹理驱动每个水面实例，插件自有 MPC 存储窗口原点和跨度。

业务资产接口为 `/TEShaderLibrary/_Core/MPC_Weather.Global_WindStrength` 与 `/TEImpactFX/PhysicalMaterials/PM_Surface_Water_01`。运行时使用引擎原生 Niagara、ProceduralMeshComponent、渲染与物理模块。启用 Substrate 并生成网格距离场。项目的 DefaultGame.ini 中包含下述 Cook 配置，保证通过代码选取的预设和特效均随包交付。

```ini
[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/TEWaterSystem")
```

## 自动化验收

在 D3D12 编辑器中打开验证关卡，停止 PIE，在 Session Frontend 的 Automation 标签运行 `TitanExclusion.Water.Showcase`。测试启动独立 PIE，读取双点扰动与滚动后的 GPU 高度，比较浅滩焦散和岸线泡沫开关前后的场景线性像素，并核对摄像机、水位、氧气、收枪回调和刚体上浮。

性能验收使用 RTX 3060 12GB、1920 × 1080、整帧不超过 6.94 ms。验证关卡的编译和功能测试与目标硬件性能测试分别记录。
