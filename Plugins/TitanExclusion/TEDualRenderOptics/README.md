# TEDualRenderOptics

UE 5.8 / Win64。运行时组件在拥有镜片的本地玩家视图中显示 PiP 图像。标准预设提供 1×、4×、8× 三种倍率，默认捕获分辨率为 512 × 512。

## 验收场景

在内容浏览器中打开 `/TEDualRenderOptics/Maps/L_DualRenderOptics_Showcase_01` 并进入 PIE。固定的 90° 主相机对着 25 m、100 m 和 250 m 的图像校准板。按 1、2、3 分别选择三种倍率，按 F 切换双渲染与单通道，按 Q 查看出瞳偏移及回中。场景初始为 4×，按住鼠标右键开镜，松开后进入腰射。

## 接入

1. 为本地玩家的镜片建立独立材质槽。镜片网格的原点位于圆心，局部 +X 为前方，+Y 为纹理右边，+Z 为纹理上边。UV0 覆盖整个孔径。
2. 给角色或展示对象添加 `UTEScopeOpticComponent`。在本地玩家已持有控制器后调用 `BindLens(Mesh, Slot, LocalRadiusCm, PlayerController, bFirstPersonProjection)`，再调用 `SetOpticPreset(Preset)`。最后一个布尔参数默认关闭，使用项目第一人称 WPO 时开启。
3. 用 `SetADSAlpha(0..1)` 传入动画权重。组件会读取视角增量，外部动画也可用 `InjectEyeboxOffset(FVector2D)` 叠加镜片半径单位的偏移。腰射时停止组件更新并释放捕获资源。
4. 用 `SetRenderMode(ETEOpticRenderMode::SinglePassFallback)` 接入画质设置。回退模式在镜片范围内放大主视图场景色，细节受主视图采样分辨率限制。TruePiP 另行渲染窄视锥，可以解析更多远景细节。主相机始终保持原 FOV。

`Content/Presets` 的配置保存倍率、捕获分辨率和频率上限、出瞳半径、晃动灵敏度与恢复速度、色散、畸变、分划颜色及强度。标准配置的捕获上限为 60 Hz。该上限与主视口刷新率独立。捕获隐藏绑定网格的所有者，推荐将近景镜片和镜筒挂在同一所有者下。

## 依赖与复测

插件对 `TEFirstPersonView` 的投影函数和参数集，以及 `TEShaderLibrary` 的黑色占位纹理建立单向依赖。安装时保留这两个项目插件。将归档中的 `TEDualRenderOptics` 解压到项目的 `Plugins/TitanExclusion`。

在展示关卡、PIE 已停止的情况下，从 Session Frontend 的 Automation 运行 `TitanExclusion.DualRenderOptics`。像素测试读取 1280 × 720 的游戏视口，PNG 输出到 `Saved/Reports/TEDualRenderOptics`。整帧 6.94 ms 性能门禁需要在目标 RTX 3060 与实际地图上计时。

## 巡检器白名单

生产 Rule 03 已完整收录全部 15 份母材质，含 `/TEDualRenderOptics/Materials/M_Master_SubstrateOpticsLens_01`。业务镜片实例与静态网格材质槽按最终父级的完整路径校验。可在 Automation 运行 `TitanExclusion.AssetAudit.ProductionRule03` 复核准入，在 `TitanExclusion.DualRenderOptics` 复核镜片渲染行为。
