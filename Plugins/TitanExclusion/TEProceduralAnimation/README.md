# TEProceduralAnimation

UE 5.8 第一人称视模动画 Runtime 模块。插件包含三份原生 Data Asset、双插槽参考件和可直接运行的验证关卡。

## 运行验证关卡

打开 `/TEProceduralAnimation/Maps/L_ProcAnim_Showcase_01` 并进入 PIE。相机正前方的固定十字是测量基准。

| 输入 | 动作 |
| --- | --- |
| WASD、左 Shift | 行走、横移、冲刺 |
| 鼠标移动 | 视角滞后与侧倾 |
| 空格 | 跳跃与落地动画 |
| 按住鼠标左键 | 连续触发视模冲量 |
| 按住鼠标右键 | 平滑进入 ADS |
| Q | 更换低位或高位倾斜瞄具 |
| 1 / 2 / 3 | 切换 AssaultRifle、SMG、SniperRifle 配置 |

## 接入角色或武器

将 `UTEWeaponProceduralComponent` 挂在角色或其持有的武器 Actor，并指定 `Preset`。为可移动的第一人称网格设置组件标签 `ProceduralWeaponRoot`，默认瞄具插槽为 `Socket_OpticAim`。使用独立相机或多网格装配时，调用 `BindViewRig(WeaponMesh, Camera)` 明确指定组件。相机应位于动画根的父级或独立层级。组件从角色或所属角色取得运动速度、移动模式及摄像机朝向变化。

| 接口 | 输入或输出 |
| --- | --- |
| `TriggerRecoilImpulse(Strength)` | 一次视模冲量。线速度单位为 cm/s，角速度单位为 °/s，水平变化取自组件的随机器 |
| `NotifyJumpOrLand(bLanding, Strength)` | 自定义移动驱动可主动通知跳跃或落地。标准 CharacterMovement 会自动产生对应事件，请使用单一事件来源 |
| `SetADSState(bAiming)`、`GetADSAlpha()` | 设定瞄准目标、读取临界阻尼过渡权重 |
| `SetOpticSocketName(Name)` | 从当前网格解析插槽，并取消之前的显式插槽覆盖 |
| `SetOpticSocketTransform(OpticRelativeToWeapon)` | 为可拆卸瞄具传入相对武器根的眼点变换。局部 +X 沿摄像机光轴，+Z 向上 |
| `FinalProceduralTransform` | 相对未施加动画的武器根姿态。默认直接驱动网格，外部动画层可关闭 `bApplyToWeaponRoot`，将 `FinalProceduralTransform * RestWorld` 应用一次 |

完整 ADS 会把眼点移到相机光轴上的 `EyeReliefCm` 处。动画可沿视线回弹和绕轴滚转。切换带旋转偏置的插槽时，求解器同时补偿位置和旋转。缺失插槽时保留自由持握动画。所有冲量和抖动只作用于显示用网格。项目若同时启用独立 FOV，可在角色集成层共享 ADS 权重。

## 帧率与复测

标量、向量和角度弹簧对恒定目标使用双精度解析解。呼吸、步态与转向目标在 240 Hz 固定时钟上采样，离散冲量和 ADS 则按事件之间的实际时间推进。比较回放时应保持输入事件时间、配置与随机种子相同。

在 D3D12 编辑器中打开验证关卡、停止 PIE，通过 Automation 运行 `TitanExclusion.ProceduralAnimation`。测试记录跨帧率轨迹差、三份预设的连续冲量峰值及恢复残差，并读取两档真实网格插槽的世界变换。原始截图保存在 `Saved/Reports/TEProceduralAnimation/`。使用 UE Python Commandlet 运行 `Scripts/AuditPackage.py` 可复核资产命名、依赖与递归 Legacy 引用。
