# 07 · TEProceduralAnimation 二阶弹簧与显示姿态

武器视模的位移、旋转、呼吸和步态由一个组件汇合。美术提供局部空间眼点、参考姿态与预设，输入层提供事件时间。回放要比较相同时间点的姿态，而非各刷新率下相同的帧编号。

```text
velocity / grounded / camera delta -> fixed-clock gait and look targets
jump / land / visual impulse ------> translation + rotation springs
ADS target -----------------------> ADS spring -> eye transform + camera pose
                                    -> FinalProceduralTransform -> movable mesh
```

## 弹簧怎样调

对恒定目标 g，令 `e=x-g`，系统满足 `e''+2ζωe'+ω²e=0`，`ω=2πf`。提高频率 f 会缩短响应，阻尼比 ζ 决定过冲。ζ 接近 1 时快速回到目标，低于 1 时可见回摆。求解器对恒定目标用双精度解析演化；呼吸、步态与视角目标在 240 Hz 固定时钟更新。不同帧率下复测时固定事件时间与随机种子，输入采样不同也会改变轨迹。

从一项动作开始。先固定相机、关掉大幅步态，观察静止呼吸一周期；再走直线和横移，比较 WalkHz、SprintHz、LookLag 和 StrafeRoll。最后才调整瞬时视模冲量与 RecoveryHz、RecoveryDamping。位移使用 cm、旋转用度、频率用 Hz。三份 DA 体现不同游戏动画节奏；冲量仅传给显示网格。

## API、空间与插槽

|接口|约定|
|---|---|
|`FTESpringDamperFloat / Vector / Rotator`|保存状态并对给定时长推进。事件改变速度，下一帧应沿用已有状态。|
|`UTEWeaponProceduralDataAsset / UTEWeaponProceduralComponent::BindViewRig`|指定预设、可移动的动画根和 CameraComponent。相机挂在动画根之外。|
|`TriggerRecoilImpulse(Strength) / NotifyJumpOrLand(bLanding,Strength)`|前者增加一次显示冲量；标准 CharacterMovement 可自动通知跳落，自定义移动应确定唯一事件来源。|
|`SetADSState / GetADSAlpha`|输入目标，读取连续的实际权重。该值可共享给 1P 投影与镜片。|
|`SetOpticSocketName / SetOpticSocketTransform`|同网格用插槽名，可拆件传相对武器根的变换。切回名称会清除手动覆盖。|
|`FinalProceduralTransform`|相对未叠加的基准姿态。组件已直接驱动网格时，动画层避免二次应用。|

`Socket_OpticAim` 的局部 +X 指向视轴、+Z 向上。满 ADS 时以相机前方的 EyeReliefCm 建立目标眼点，先用目标旋转乘眼点局部旋转的逆求根旋转，再扣除已旋转的眼点位移求根位置。装配改动送入新的局部变换；最终观察眼点与光轴间垂距，轴向距离另行记录。

## 实测关卡与排查

在 `/TEProceduralAnimation/Maps/L_ProcAnim_Showcase_01` 进入 PIE。WASD/左 Shift 测移动和冲刺，鼠标转向看滞后，空格跳落。左键按住生成连续的显示冲量，右键按住进入 ADS，Q 切高低眼点，1/2/3 选择三份预设。保持同一机位观察固定十字，分别记录输入后峰值、松开后的残差与换镜后误差。停止 PIE，从 Automation 运行 `TitanExclusion.ProceduralAnimation`。

|症状|排查顺序|
|---|---|
|回弹幅度随刷新率扩大|确认一次事件只发一次；记录事件时间，排查显示层另外按 Tick 施加固定幅值。|
|满 ADS 始终偏向一侧|打印眼点与根的世界和相对变换，检查传入了世界坐标或相机被挂在动画根下。|
|姿态对齐、镜内视野却晚到|让镜片读取 GetADSAlpha；检查投影端是否又对同一权重做缓动。|
|只在特定预设抖动|以相同随机种子和事件序列复现，逐项隔离步态、呼吸、外部姿态叠加。|

[动画插件随附说明](../../../Plugins/TitanExclusion/TEProceduralAnimation/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
