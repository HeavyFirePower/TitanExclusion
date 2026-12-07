# 09 · TEDualRenderOptics 镜内 PiP、回退与出瞳

高倍镜片在屏幕上占据一块局部区域。系统依据镜片投影出来的孔径与主相机投影矩阵计算捕获视锥，镜外保留原相机画面。准星、畸变、色散与动态出瞳遮罩统一在镜片表面合成。

```text
local camera + projected aperture + zoom -> capture frustum -> SceneCapture2D -> RT
ADS alpha -> mode / resource lifetime                                     |
main scene color -> single-pass fallback ---------------------------------+-> lens MID
camera delta / InjectEyeboxOffset -> damped offset -> aperture mask ------^
```

## 绑定与 API

|入口|契约|
|---|---|
|`UTEScopeOpticDataAsset`|保存倍率、分辨率、MaxCaptureRate、两种镜片材质、出瞳半径与回中速率。|
|`UTEScopeOpticComponent::BindLens(Mesh,Slot,RadiusCm,PlayerController,bFirstPersonProjection)`|传本地玩家控制器与镜片实际局部半径。独立镜片网格使用单独材质槽，原点在圆心，+X 向前、+Y 向右、+Z 向上，UV0 铺满孔径。|
|`SetOpticPreset / SetADSAlpha`|切换光学配置；逐帧送入实际 ADS 权重，在腰射释放捕获资源。|
|`SetRenderMode / InjectEyeboxOffset`|切换 TruePiP 或 SinglePassFallback。额外偏移用二维镜片半径单位，随后平滑回中。|
|`MF_Optics_PiPScope_01 / M_Master_SubstrateOpticsLens_01`|畸变、色散、暗角和分划合成；母材质全档位单 Slab。启用视模 WPO 时，绑定参数也要开启对应投影。|

TruePiP 独立渲染窄视锥到瞬态 RT，可从远景重新取样。SinglePassFallback 在镜片范围采样并放大主屏场景色，细节上限取决于当前主屏像素。腰射时检查 Capture 与 Target 释放；回退状态也无需第二次场景捕获。默认 512²，标准预设限制每秒最多捕获 60 次。记录主屏帧时间、捕获频率和镜片占屏尺寸，分别判断预算和分辨率。

## 关卡操作与调参

在 `/TEDualRenderOptics/Maps/L_DualRenderOptics_Showcase_01` 进入 PIE。固定 90° 相机看向 25、100、250 m 三张图像校准板。初始 4×；按 1/2/3 切 1×、4×、8×，按住右键看镜内，松开回腰射。F 切模式，Q 注入出瞳偏移。比较同一标板在镜内和镜外的像素宽度，并看外圈视野能否保持稳定。

先以零附加偏移校准孔径与 UV，确认分划在镜片中心。随后调 `EyeboxRadius` 和 `SwaySensitivity`，以 Q 的同一输入观察黑边遮入与释放后的恢复时间。最后微调 `BarrelDistortion` 与 `ChromaticAberration`；小面积镜片先核对实际像素覆盖，再决定增加捕获分辨率。曝光一致时对比效果更容易辨认。

|症状|定位顺序|
|---|---|
|黑屏或递归出现镜筒|核对本地 Viewer、ADS、镜片槽和 MID，检查近景几何是否归于被捕获相机隐藏的 Owner。|
|镜外也放大|记录主相机 FOV，核对业务层是否同时改世界 FOV；镜内倍率和第一人称视模角分别配置。|
|倍率正确但中心偏|检查孔径原点与轴向、实际半径、是否传对 1P 投影标志；眼点归动画与装配管理。|
|不透明暗圈消不掉|将注入偏移归零，检查回中速率与半径，再检查动画是否重复注入。|
|业务 MI 被 Rule 03 提示|核对最终父级是否为 `/TEDualRenderOptics/Materials/M_Master_SubstrateOpticsLens_01`，并检查网格实际绑定的 MI。该镜片已列入生产 Rule 03 的 15 份母材质；PiP 外观与性能按专项验收。|

从 Automation 搜索 `TitanExclusion.DualRenderOptics` 查看捕获启停、放大对照与回中测试。[双渲染随附说明](../../../Plugins/TitanExclusion/TEDualRenderOptics/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
