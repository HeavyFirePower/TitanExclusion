# TEFirstPersonBody

UE 5.8 Runtime 插件。一个全身骨架提供角色动画及动态影子，两个本地骨骼网格负责手部和双腿显示。插件使用 UE 原生组件及动画代理。

## 验证关卡

打开 `/TEFirstPersonBody/Maps/L_FirstPersonBody_Showcase_01` 并进入 PIE。验证角色使用插件自带的蒙皮参考件。

| 按键 | 功能 |
| --- | --- |
| 1 | 本地玩家视角，俯仰角 −85° |
| 2 | 观察斜射平行光投向地面的轮廓 |
| 3 | 观察远端模式下的完整角色 |
| H | 切换标准与重装预设 |
| P | 启停主骨架腿部动作，检查复制姿态 |
| V | 开关全身动态影子 |

## 接入角色

1. 给 Pawn 或 Character 添加 `UTEFirstPersonBodyComponent`，并指定 `Preset`。准备第一人称手臂、第一人称双腿和第三人称全身三个独立的 `USkeletalMeshComponent`。全身网格作为主动画源。
2. 调用 `BindMeshes(Arms, Lower, Full)`。也可为三个组件分别添加 `Arms1PMesh`、`LowerBody1PMesh`、`Body3PMesh` 标签，由组件在 BeginPlay 时绑定。双腿与全身应有兼容的骨骼名和参考姿态。手臂通常挂在第一人称相机下面。
3. 本地身份默认来自 Pawn 的玩家控制器。需要人工预览时可调用 `SetIsLocallyControlled(bool)`，调用 `UsePawnLocalControl()` 恢复自动识别。独立武器 Actor 的 Owner 应指向角色，以便 UE 对各个观察者正确应用 OnlyOwnerSee。
4. 调用 `SetShadowCastingEnabled(bool)` 可覆盖预设的投影开关，`UsePresetShadowSetting()` 恢复预设值。装备挂入或离开身体层后，其可见性与投影标志会随层级刷新。释放组件或更换网格组合时，`UnbindMeshes()` 恢复已接管的组件设置。

| 身体层 | 本地玩家 | 远端模式 | 动态影子 |
| --- | --- | --- | --- |
| Arms1PMesh | OnlyOwnerSee | 隐藏 | 关闭 |
| LowerBody1PMesh | OnlyOwnerSee，复制全身骨架的同名骨骼姿态 | 隐藏 | 关闭 |
| Body3PMesh | OwnerNoSee，投影开启时启用 CastHiddenShadow | 完整显示 | 由预设或显式覆盖控制 |

## 网格与预设

`UpperBodyHideBone` 默认取 `spine_03`，遮罩覆盖整个子树。双腿保留自己的姿态缓冲，全身源继续提供完整头部、背包、双臂和腿部的蒙皮。全身网格在拥有者视图中持续刷新骨骼，远端模式使用原网格的动画可见性策略。

`LowerBodyHiddenMaterialSlots` 可填写腰带、胸挂等额外遮挡件的材质槽名，两套示例预设使用 `WaistGear`。衣领等上身部件应由被遮罩的骨骼驱动，跨上下身蒙皮的装备也可以独立拆槽。参考模型为左右靴、上身、长裤与腰带提供了独立槽位。

| 预设 | 开始 / 最大低头角 | 最大后退 | 双腿基础位移 X | 响应速率 |
| --- | --- | ---: | ---: | ---: |
| DA_FPBody_TacticalDefault_01 | 22° / 85° | 10 cm | −1 cm | 17 /s |
| DA_FPBody_HeavyArmor_01 | 15° / 80° | 16 cm | −2 cm | 20 /s |

俯仰角取自本地玩家的实际相机。角度归一化后读取 `RetractionCurve`，以按秒计算的指数响应平滑逼近目标。位移沿角色局部前后轴，以厘米计量，只作用于双腿显示层。更换角色体型、相机位置或护甲蒙皮后，应在新组合上复测近裁面余量。

## 复测与参考源件

在 D3D12 编辑器打开验证关卡、停止 PIE，在 Automation 中运行 `TitanExclusion.FirstPersonBody`。三项测试分别检查拥有者与远端标志及动态骨骼复制、双预设下的蒙皮顶点与像素遮挡、地面影子及远端几何体。地面像素对照使用同机位、同曝光，独立关闭头、背包和四肢，并以投影关闭的画面作为对照。截图保存在 `Saved/Reports/TEFirstPersonBody/`。

通过 UE Python Commandlet 执行 `Scripts/AuditPackage.py` 可检查新挂载点的命名、内容蓝图、重定向器、外部内容引用及递归 Legacy 引用。可重导的 FBX 源件位于 `Resources/Reference/`，运行时使用已保存的 UE 骨骼网格。
