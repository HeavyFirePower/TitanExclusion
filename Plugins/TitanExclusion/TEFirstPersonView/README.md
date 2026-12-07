# TEFirstPersonView

UE 5.8 Runtime 插件。第一人称渲染网格使用独立水平 FOV，并在相机前方探测到遮挡时压缩渲染深度。角色碰撞、游戏射线与第三人称网格继续使用世界坐标。插件依赖同工程的 TEShaderLibrary 着色函数、物理材质参数与占位资源。

## 运行验证关卡

打开 `/TEFirstPersonView/Maps/L_FirstPersonView_Showcase_01` 并开始 PIE。相机水平 FOV 为 105°，与参考墙面垂直距离为 15 cm。按 P 切换投影，按住鼠标右键平滑切换至 38° ADS，松开返回 55°。测试组合体由一个原生静态网格构成，包含金属壳体、开放校准环、皮肤与袖口材质槽。

## 角色接入

1. 在角色上添加 `UTEFirstPersonViewComponent`。使用 `MI_Weapon1P_Standard_01`、`MI_Skin1P_Standard_01`、`MI_Cloth1P_Standard_01` 或其业务子实例作为第一人称网格的材质。
2. 默认 `HipFireFOV = 55°`、`ADSFOV = 38°`、`BaseDepthScale = 0.18`。把 `SetADSTransitionAlpha(Alpha, InterpSpeed)` 接到角色的开镜过渡，Alpha 取 0 至 1，InterpSpeed 为每秒的指数插值率。设为 0 会立即到达指定值。
3. 组件在 BeginPlay 处理角色已有的第一人称材质网格。动态换装后对新组件调用 `PrepareViewMesh`。给第三人称模型分配其常规母材质。近墙探测默认使用 Visibility，墙体应能阻挡该通道。
4. 使用 `GetWorld()->GetSubsystem<UTEFirstPersonViewSubsystem>()` 访问 `SetGlobalOverride` 和 `ClearGlobalOverride`。覆盖项包含启用状态、目标视模 FOV 和基础深度倍率。

## 投影与边界

参数集为 `/TEFirstPersonView/Core/MPC_FirstPerson_View_01`。系统从主透视视图的实际投影矩阵推导水平 FOV，写入相机位置、正交基、弧度 FOV 和近裁面。编辑器使用活动透视视口。每个世界共享一组 MPC，适用于单本地玩家主视图；分屏、双目 VR 和独立捕获相机需要每视图参数传递。

对前向深度为 `z` 的顶点，以视模空间斜率乘 `tan(WorldFOV/2) / tan(WeaponFOV/2)` 构造新视线。随后沿该视线缩短深度，同时保持屏幕投影比例。命中墙体时按探测到的表面法线计算每条视线与墙平面的交点，给近裁面留 0.25 cm、给墙面留 0.5 cm 间隙。验收用例为位于近裁面外的连续墙面。前向探测的碰撞面及实际相机近裁面共同决定有效区间。

三份母材质继承封版 Weapon、Skin、Cloth 的材质图，只在 WPO 接入 `MF_FirstPerson_Projection_01`。低、中档均为 1 Slab / 8 B/px。高、史诗档的标准预设分别为 1 Slab / 20、20、16 B/px。瞄具发光可通过 Weapon1P 的 Emissive_Map 与 Emissive_Color_Intensity 控制。

## 重跑验收

- 在 D3D12 编辑器中打开验证关卡并停止 PIE，在 Automation 中运行 `TitanExclusion.FirstPersonView`。AssetContract 检查母材质拓扑、实例参数面板及函数可达性。NearWall 对比独立 FOV 的参考轮廓、宽角未投影画面、带墙投影画面与无遮挡投影画面的 GPU 线性深度。
- 可使用 `UnrealEditor-Cmd.exe <工程.uproject> -run=pythonscript -script="<插件路径>/Scripts/AuditFirstPerson.py" -unattended -nop4 -AllowCommandletRendering -d3d12` 执行第一人称资产专项巡检。报告位于 `Saved/Reports/TEFirstPersonView/FirstPersonAudit.json`。它分别记录三份合法父材质和继承它们的正式业务实例。
