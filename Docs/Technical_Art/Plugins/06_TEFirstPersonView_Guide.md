# 06 · TEFirstPersonView 独立视模 FOV 与近墙投影

这个插件解决同一画面内两个不同的构图要求。主相机保留周边视野，视模按独立的水平 FOV 显示。墙边的显示修正发生在网格的 WPO；动画眼点、角色胶囊与碰撞查询仍使用原组件空间。

```text
local camera / editor perspective -> world subsystem -> MPC_FirstPerson_View_01
ADS alpha -> component -> weapon FOV -----------------------------^
forward probe -> wall plane / near plane -------------------------^
world vertex -> camera basis -> lens ratio -> compressed ray -> WPO -> Substrate
```

## 从视空间到 WPO

把顶点相对相机的位置投影到 Forward、Right、Up，求前向深度 z 与两个横向分量。在 z 为正的有效区间，将横向斜率乘以 `tan(WorldFOV/2)/tan(WeaponFOV/2)`。这使同一主相机得到目标视模 FOV 的屏幕比例。再沿新的视线同时缩短三个分量，保持透视除法后的屏幕位置。转换回世界坐标，取“目标位置减原位置”接 WPO。

近墙时，前向查询返回墙面位置与法线。各顶点投影视线与该平面求交，给近裁面留 0.25 cm、墙面留 0.5 cm。局部几何只有位于可用深度区间才有空间显示；验收应记录真实 near clip、墙形和当前摄像机。一个 World 共用一份 MPC，分屏和双目需要逐视图参数设计。

## C++ 与资产接口

|接口|接线方式|
|---|---|
|`UTEFirstPersonViewComponent::SetADSTransitionAlpha(Alpha,InterpSpeed)`|业务输入 0–1，插值率按秒；0 直接采用输入。如果动画已经生成平滑 ADS 权重，用 0 可避免双重缓动。|
|`GetWeaponFOV / PrepareViewMesh`|读当前视模角度；动态换装后对新一人称网格调用 PrepareViewMesh，检查可见 bounds。|
|`UTEFirstPersonViewSubsystem::SetGlobalOverride / ClearGlobalOverride`|用于固定视模参数做 A/B 验证；恢复覆盖后再测角色实际输入。|
|`MF_FirstPerson_Projection_01`|读取相机位置、方向基、弧度 FOV、DepthScale 和近墙数据。母材质提供 WPO 接口。|

选 `MI_Weapon1P_Standard_01`、`MI_Skin1P_Standard_01`、`MI_Cloth1P_Standard_01` 或其子实例给相应材质槽。三套均为单 Slab；低两档均 8 B/px，高两档常规预设依次为 20、20、16 B/px。普通第三人称身体使用自身表面材质。镜片也要让光学组件知晓是否启用了 1P 投影。

## 同机位对照练习

打开 `/TEFirstPersonView/Maps/L_FirstPersonView_Showcase_01` 进入 PIE，固定 105° 世界 FOV 和距参考墙 15 cm。按 P 切投影；按住/松开右键比较 38° ADS 和 55° 腰射。依次记录开放环轮廓、枪体轮廓和墙面深度。调整前先恢复 `BaseDepthScale=0.18`，每次只改 FOV 或压缩之一。用 Automation 搜索 `TitanExclusion.FirstPersonView`，`NearWall` 比较 GPU 深度，`AssetContract` 核对材质与图表。

|症状|排查|
|---|---|
|枪身宽度突变|确认水平 FOV、度转弧度与材质父级；看主相机是否也在做第二次缩放。|
|换上配件后只有配件穿墙|检查新增网格材质槽及 PrepareViewMesh，确认有相同 WPO 函数。|
|薄墙或斜墙仍有遮挡|确认墙阻挡探测通道、表面法线与近裁面；记录具体视线，区分未命中与有效深度不足。|
|其他玩家的网格也被挤近|检查本地显示层、共享材质分配和 Owner 可见性。|

[视模投影随附接入说明](../../../Plugins/TitanExclusion/TEFirstPersonView/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
