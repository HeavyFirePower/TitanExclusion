# DBuffer 贴花与双面植被

第 8 组包含两份母材质。母材质位于 `/TEShaderLibrary/PBR/Masters/`，标准实例为 `/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Decal_Standard` 与同目录的 `MI_Preset_PBR_Foliage_Standard`。以下贴图默认值均指向 `/TEShaderLibrary/_Core/Textures/` 下的普通 Texture2D。

## 贴花输出与覆盖率

贴花采用 Deferred Decal 域和 Translucent 混合。UE 5.8 的原生贴花例外为 **Slab BSDF → Substrate Convert To Decal → Front Material**。Convert To Decal 接收单个 Slab 和逐像素 Coverage。接收面开启 Receives Decals，使用颜色、法线和粗糙度 DBuffer 响应。WPO 断开。接收面在项目的 Lumen 光照下使用修改后的表面数据，发光强度单独控制。

覆盖率为 `saturate(mask.R × Opacity_Multiplier × pow(saturate(ORM.R), max(Edge_Fade_Hardness, 0.001)))`。在灰度过渡区，提高指数会收缩贴花。图集使用 Decal Component 的线性 Decal Color 传入矩形，RG 为起点，BA 为宽高。默认白色选取整图。采样坐标为 `frac(RG) + frac(UV0 × Decal_UV_Tiling) × BA`。例如 (0.5, 0, 0.5, 0.5) 选取右上象限（按 UV 原点计）。四张表面图与发光图共用此坐标，图集边缘需留 mip 扩边。

| 分组 | 顺序 | 参数 | 默认 | 作用 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Normal_Map | 开 | 关闭后使用平坦切线法线 |
| 00_Global_Switches | 1 | bUse_Emissive | 关 | 静态启用发光分支 |
| 01_Decal_Surface | 10 | Decal_BC | T_Default_White_BC | sRGB 底色 |
| 同上 | 11 | Decal_ORM | T_Default_ORM | R 磨损覆盖，G 粗糙度，B 金属度 |
| 同上 | 12 | Decal_N | T_Default_N | 切线法线 |
| 同上 | 13 | Decal_Opacity_Mask | T_Default_White_BC | R 通道覆盖 |
| 同上 | 20 | Decal_UV_Tiling | 1 | 矩形内部重复次数 |
| 同上 | 30 | Decal_Tint | 白 | 线性 RGB 乘色 |
| 同上 | 31 | Opacity_Multiplier | 1 | 整体覆盖增益 |
| 同上 | 32 | Roughness_Mult | 1 | ORM.G 乘数 |
| 同上 | 33 | Normal_Strength | 1 | 缩放法线 XY 并归一化 |
| 同上 | 34 | Edge_Fade_Hardness | 1 | 控制磨损指数 |
| 02_Decal_Emissive | 10 | Emissive_Map | T_Default_White_BC | 发光图 RGB |
| 同上 | 30 | Emissive_Color_Intensity | 白 | HDR 线性 RGB 乘数，可超过 1 |

## 双面植被与天气

Masked、Two Sided、单 Slab。双面 Wrap 使用 SSS MFP 表达透光距离，`MFP = max(Subsurface_Tint.rgb, 0) × max(Subsurface_Intensity, 0)`，单位 cm。关闭透光时 MFP 为零。裁剪来自 Opacity_Mask.R，ORM.R 连接环境遮蔽。普通 UV0 同时驱动四张表面图。

| 分组 | 顺序 | 参数 | 默认 | 作用 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Subsurface_Translucency | 开 | 启用叶片透光距离 |
| 同上 | 1 | bUse_Wind_Animation | 开 | 静态选择顶点偏移 |
| 同上 | 2 | bUse_Weather_Wetness | 开 | 复用 Common/MF_Substrate_Wetness |
| 01_Foliage_Surface | 10 | Foliage_BC | T_Default_White_BC | 叶片颜色 |
| 同上 | 11 | Foliage_ORM | T_Default_ORM | 遮蔽、粗糙度、金属度 |
| 同上 | 12 | Foliage_N | T_Default_N | 切线法线 |
| 同上 | 13 | Opacity_Mask | T_Default_White_BC | R 控制轮廓 |
| 同上 | 20 | Foliage_UV_Tiling | 1 | UV0 等比平铺 |
| 同上 | 30 | Foliage_Tint | 白 | 叶片乘色 |
| 同上 | 31 | Roughness_Mult | 1 | 粗糙度乘数 |
| 同上 | 32 | Normal_Strength | 1 | 法线 XY 强度 |
| 同上 | 33 | Subsurface_Tint | (0.25, 0.8, 0.12) | 各色通道的相对透光距离 |
| 同上 | 34 | Subsurface_Intensity | 0.6 | 透光距离乘数 |
| 02_Wind_And_Weather | 30 | Wind_Intensity | 1 | 整株风幅乘数 |
| 同上 | 31 | Wind_Frequency | 1 | 主摆动频率，Hz |
| 同上 | 32 | Wetness_Sensitivity | 0.8 | 乘 MPC 的 Global_RainWetness |

`/TEShaderLibrary/PBR/Functions/Foliage/MF_Foliage_WindSway` 只计算顶点位移。P 为形变前世界坐标（cm），t 为秒，顶点色 R 的 0 固定叶根、1 允许最大摆幅。MPC_Weather 的 Global_WindStrength 默认为 1。

```hlsl
phase = dot(P.xy, float2(0.007, 0.004)) + t * Wind_Frequency * (2 * PI);
wave = sin(phase);
#if !MATERIAL_QUALITY_LOW
wave += 0.18 * sin(3.71 * phase);
#endif
offsetWS = float3(0.894427, 0.447214, 0) * 4.0 * Global_WindStrength
         * Wind_Intensity * saturate(vertexColor.r) * wave;
```

## 跨引擎移植

| 输入或功能 | Unity URP | Unity HDRP | CryEngine |
|---|---|---|---|
| 贴花矩形与投影 | Decal Renderer Feature、DBuffer、Decal Shader Graph。Projector 的 Tiling/Offset 传矩形 | Decal Projector 配合 Decal Shader，映射底色、Normal 与 Mask Map | 用投影贴花选择接收几何，映射 diffuse、normal、gloss 和 opacity |
| PBR 与覆盖 | 用覆盖率公式驱动 Alpha，按接收通道设置法线和 MAOS，smoothness = 1 − roughness | 按 HDRP 通道重包 metallic、smoothness 和遮罩，分别设置各通道权重 | 转换粗糙度为项目的 gloss 标度，单独传边缘磨损 |
| 叶片透光与裁剪 | 双面 Alpha Clip，在支持的光照扩展中以背光项近似透射 | 双面、Alpha Clipping、透射材质及厚度/扩散配置，按逆光参考匹配 Tint | Vegetation 着色配置中映射 opacity test、双面与叶片背光 |
| 风与潮湿 | 顶点阶段用形变前世界坐标、顶点色 R 和全局风雨变量，米转 cm 后求相位，最终偏移转回米 | 同一函数驱动 Vertex Position，保证深度、阴影和运动矢量通道使用一致的位移 | 在植被顶点着色阶段映射弯曲权重和全局风；统一长度单位，并以材质质量开关剪除高频项 |

Unity 投影器的矩形坐标、接收器与图集设置见 [URP Decal Projector](https://docs.unity.com/en-us/engine/6000.6/manual/visual-effects/decals/renderer-feature-decal/projector-reference) 和 [HDRP Decal Projector](https://docs.unity.cn/Packages/com.unity.render-pipelines.high-definition%4017.1/manual/decal-projector-reference.html)。跨引擎列为移植映射，验收平台为 UE 5.8 D3D12/SM6。


CryEngine 植被移植可使用 Leaves 的透光配置，并将主摆动、细枝颤动分别映射到相应弯曲权重。贴花材质提供 Alpha Multiplier/Falloff 及 Opacity 调节。[CryEngine Vegetation Shader](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/29449329) · [CryEngine 贴花材质](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/23308151)

## UE 5.8 验收口径

在主工程运行 `Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Library`，可用 `-Editor` 指定 UnrealEditor-Cmd.exe。四个独立进程按 Low、Medium、High、Epic 编译九份 PBR 母材质、十六个函数的全部输出以及十五个预设。三项新功能每档另外遍历玻璃 16、贴花 4、植被 8 种静态开关组合。资产注册表检查覆盖插件内容包及主工程从 Legacy 之外递归可达 Legacy 的引用。

Lookdev 对照使用同一台相机。玻璃测试将亮度设为 0.18，便于从截图辨认色卡纹理在曲面上的移动。贴花比较覆盖率 0、1 和图集裁剪。植被使用顶点风频率 0 冻结相位，比较全局风强 0 与 1，再分别切换次表面与雨湿。图像差异以视口中心 360 × 240 像素的平均 RGB 绝对差记录。测试后核对了主关卡、三个照明子关卡的 SHA-256 和 19 个原有 Actor 的变换。渲染对照（本地 `Saved/Reports/TEShaderLibrary/Library/Lookdev.jpg`） · 封版审计（本地 `Saved/Reports/TEShaderLibrary/Library/Audit.json`）

本轮运行于 RTX 5070 Ti。RTX 3060 12 GB 在 1080p 的整帧 6.94 ms 指标仍需目标机计时。既有 Cloth、Skin、Weapon 通过质量开关选择原生 Substrate 输出，Vehicle 通过静态开关选择输出，High/Epic 默认资源为 2 Slab。这四份既有图保留各自的质量分支。
