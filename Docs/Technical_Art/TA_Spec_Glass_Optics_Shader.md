# 建筑与载具玻璃着色规范

## 资产与适用范围

`/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Glass` 用于建筑窗、载具玻璃和普通镀膜玻璃外观。发布预设位于 `/TEShaderLibrary/PBR/Presets/`。Clear 延续此前白色 Tint、0.08 基础不透明度和 0.05 粗糙度。Bulletproof 采用微绿透射 (0.79, 0.92, 0.85)、0.18 基础不透明度、0.22 粗糙度乘数和 0.25 脏污不透明度增益。它表现夹层玻璃的颜色与磨损；材质只描述可见表面。

## 参数字典

| 分组 | 排序 | 参数 | 母材质默认值 | 用途 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Glass_Textures | 关 | 静态启用三张表面贴图 |
| 00_Global_Switches | 1 | bUse_Refraction | 开 | 在折射输出与单位折射率之间静态选择 |
| 00_Global_Switches | 2 | bUse_AR_Coating | 关 | 启用玻璃表面反射偏色 |
| 01_Base_Glass | 10 | Glass_Dirt_BC | T_Default_White_BC | sRGB 颜色，采样转换到线性空间 |
| 01_Base_Glass | 11 | Glass_ORM | T_Default_ORM | 线性 R 为脏污覆盖，G 为粗糙度，B 保留 |
| 01_Base_Glass | 12 | Glass_N | T_Default_N | 切线空间法线 |
| 01_Base_Glass | 20 | Glass_UV_Tiling | 1.0 | 三张普通贴图共用 UV0 × 平铺 |
| 01_Base_Glass | 21 | IOR | 1.52 | 折射与介电反射的空气界面折射率 |
| 01_Base_Glass | 30 | Glass_Tint | (0.92, 0.96, 0.95) | 线性 RGB 透射染色 |
| 01_Base_Glass | 31 | Base_Opacity | 0.15 | 清洁面的基础吸收权重 |
| 01_Base_Glass | 32 | Dirt_Opacity_Boost | 0.65 | 脏污覆盖附加吸收 |
| 01_Base_Glass | 33 | Glass_Roughness_Mult | 0.08 | 清洁面粗糙度，启用贴图时乘 ORM.G |
| 01_Base_Glass | 34 | Glass_Normal_Strength | 1.0 | 切线空间法线 XY 强度 |
| 03_Surface_Coating | 30 | AR_Coating_Tint | (0.15, 0.45, 0.85) | 镀膜的反射偏色 |
| 03_Surface_Coating | 31 | AR_Coating_Intensity | 0.35 | 镀膜反射的美术权重 |

占位图均位于 `/TEShaderLibrary/_Core/Textures/`。默认 ORM 的 R 为 1，因此开启贴图但仍使用占位图时，整面玻璃将获得均匀的脏污增益。局部污迹、浅划痕和裂纹的图案由业务实例的 RGB 与法线输入给出。贴图关闭时不需要业务资源。

## 光照与透射

双面、彩色透射、Surface Forward Shading。原生 Simple Volume Slab 直接连接 Front Material，Diffuse Albedo 为零。反射交由引擎评估，WPO 断开，全部纹理为单象限普通 Texture2D。对于清洁玻璃，令 d=0，忽略贴图。对于带磨损的玻璃，令 d 为 ORM.R，C 为线性污迹 RGB。

```hlsl
opacity = saturate(Base_Opacity + d * Dirt_Opacity_Boost);
T = saturate(Glass_Tint * lerp(1, C, saturate(d))) * (1 - opacity);
MFP = -referenceThickness / log(clamp(T, epsilon, 1 - epsilon));
F0 = square((max(IOR, 1) - 1) / (max(IOR, 1) + 1));
coatedF0 = F0 * lerp(1, saturate(AR_Coating_Tint), saturate(AR_Coating_Intensity));
refractionIndex = bUse_Refraction ? IOR : 1;
```

MFP 逐通道计算。实现使用原生 Transmittance-To-MeanFreePath 保护端点，参考厚度采用引擎默认 0.01 cm。IOR 为 1.52 时空气界面的 F0 约 0.0426。关折射仍保留介电高光；单位折射率消除画面位移。透射与折射是不同的控制项。镀膜色是可移植的 RGB 反射近似。双面闭合模型会绘制远近两个界面，建议用最终网格检查透光和排序。[Epic Substrate 材质概览](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-substrate-materials-in-unreal-engine)

## 跨引擎映射

| 功能 | Unity URP | Unity HDRP | CryEngine |
|---|---|---|---|
| 双面玻璃与反射 | Transparent Lit / Shader Graph，双面渲染，按需要扩展镜面色 | Transparent Lit、双面设置和镜面输入 | Glass Shader，配置环境反射、颜色与透明度 |
| 染色透射 | 按 RGB 吸收调制场景背景，结合透明队列和雾核验 | Transmittance Color、Absorption Distance 与 Thickness，统一场景单位 | 用玻璃 tint、吸收或雾参数匹配参考厚度下的图像 |
| 屏幕折射 | 在启用 Opaque Texture 的渲染器读取场景色，单独测试透明物体排序 | 配置相机 Frame Settings 与材质折射模型 | 启用玻璃折射，在有细节的背景前复核 |
| 业务贴图与磨损 | 复用 UV0、ORM 通道和切线法线，smoothness = 1 − roughness | 同左，按 Mask Map 约定重新打包 | 将通道映射到 Glass Shader 的 gloss、normal 和 opacity |
| 静态裁剪 | 使用本地 shader keywords | 在 Shader Graph 或自定义材质中生成明确的关键字变体 | 用对应材质特性和生成标志分别编译 |

[Unity HDRP 折射 Frame Settings](https://docs.unity3d.com/cn/Packages/com.unity.render-pipelines.high-definition%407.4/api/UnityEngine.Rendering.HighDefinition.FrameSettingsField.html) · [CryEngine Glass Shader](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/29448946)

## 验收复现

工程根目录运行 `./Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Glass`。每档使用独立 D3D12/SM6 进程编译母材质、三个预设及四个静态开关的十六种组合；依赖检查含主工程到 Legacy 的递归可达性。四档可共用默认 shader resource。UE 的纹理查询估算、绑定采样器数及 Base Pass PS 最大指令数分列统计；实际透明物体覆盖率与过绘对 GPU 帧时也有影响。将 0–1 业务贴图采样开关关闭，仅意味着三张材质贴图从分支中裁剪，前向光照和场景折射仍有成本。

### 基础玻璃历史实测

| 画质 | Clear 最大 PS 指令 / 采样器 | Bulletproof 最大 PS 指令 / 采样器 | Slab / B 每像素 |
|---|---:|---:|---:|
| Low | 4629 / 5 | 4656 / 8 | 1 / 16 |
| Medium | 4629 / 5 | 4656 / 8 | 1 / 16 |
| High | 4629 / 5 | 4656 / 8 | 1 / 16 |
| Epic | 4629 / 5 | 4656 / 8 | 1 / 16 |

两个默认预设的引擎像素采样估算均为 3，VT 查询为 0。项目级检查扫描 73 个插件内容包，出站内容依赖、蓝图、重定向器均为 0；14 个 Legacy 目录外的业务资产包递归引用 Legacy 为 0。四档材质编译均为 0 错误、0 警告。

色卡前使用现有球体网格建立临时弧面。从 1280×720 固定视口中心提取 360×240 样区，比较 8 位显示 RGB 的平均绝对差。折射开关 20.67，重复拍摄 0.26，仅变更脏污不透明度增益 0.55，仅开启镀膜 2.40。脏污不透明度单项差异较小。所有临时实例位于瞬态包；测试后 4 个关卡 SHA-256 和 19 个已加载 Actor 变换复核一致。

完整审计（本地 `Saved/Reports/TEShaderLibrary/Glass/Audit.json`） · 同机位对照图（本地 `Saved/Reports/TEShaderLibrary/Glass/Glass-Lookdev.jpg`）

## 全库图表清理与玻璃拓扑复核

Glass 移除了 16 个不可达表达式，包括旧 Slab、法线采样、UV 节点及废弃的命名重路由。保留了直接接入 Front Material 的原生 Slab、独立折射输出和全部有效输入。本次拓扑复核时玻璃提供 Clear 与 Bulletproof 两套业务预设，以及表面反射镀膜参数。

全库覆盖 7 个母材质与 14 个函数。对所有材质输出和函数输出反向追踪，同时解析命名重路由的隐式引用。清理前后逐项比对有效连接及输出源，落盘后复核 1,862 个可达表达式。函数通过瞬态调用材质连接全部 30 个输出，在四档 D3D12/SM6 中分别编译。编译均为 0 错误、0 警告。

重新打开全部图表并读取 Slate 实际边框。节点重叠、注释框重叠、落在所属框外的节点、跨分区可见连线和逆向可见连线均为 0。跨分区信号由现有命名重路由传递。预设 Base_Tint 使用线性 RGBA，Weapon_Base 为 (0.18, 0.19, 0.21, 1)，Vehicle_Base 和 Vehicle_UDIM 为 (0.26, 0.29, 0.24, 1)。

全库拓扑与编译报告（本地 `Saved/Reports/TEShaderLibrary/GraphCleanup/Audit.json`）

## 内嵌投影与 HUD 预设

`/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Glass_ParallaxHUD` 开启静态投影开关。给 Projection_Mask 指定线性 Masks 贴图，红通道白色表示笔画。预设继承黑色占位，指定图案后即可显示。玻璃沿用原有 Simple Volume 单 Slab。

| 02_Parallax_Projection 排序 | 参数 | 默认值 |
|---:|---|---|
| 2 | bUse_Parallax_Projection | 关 |
| 10 | Projection_Mask | T_Default_Black |
| 20 | Pattern_Scale | 1.0 |
| 21 | Projection_Depth | 0.35 |
| 30 | Projection_Color | (0.1, 0.85, 1.0, 1.0) |
| 31 | Projection_Brightness | 12.0 |

`/TEShaderLibrary/PBR/Functions/Glass/MF_Glass_ParallaxProjection` 默认取 UV0，将表面指向相机的世界向量转换至切线空间。视差深度采用 UV 单位。Pattern_Scale 增大会围绕纹理中心缩小图案。边界判定使用未截断的坐标，采样器使用 Clamp。

```hlsl
P = (UV - V.xy * Projection_Depth / max(abs(V.z), 0.15) - 0.5) * Pattern_Scale + 0.5;
inside = all(P >= 0) && all(P <= 1);
coverage = saturate(mask.Sample(clampSampler, P).r * inside);
emission = coverage * Projection_Color.rgb * Projection_Brightness;
transmission = baseTransmission * (1 - coverage);
```

发光接入 Slab Emissive Color，局部透射衰减先于 Transmittance-To-MFP，因此亮背景上的笔画仍有对比度。关闭静态开关时恢复原透射分支。URP、HDRP 与 CryEngine 移植时统一视线方向与切线基，使用同一 UV 运算、边界测试、线性发光和背景透射衰减。
