# M_Master_Substrate_Skin · 角色皮肤与第一人称手臂

## 使用范围与质量档

母材质位于 `/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Skin`。使用普通 2D 贴图和单象限 UV0，支持静态网格与骨骼网格。WPO 断开。Low / Medium 在编译期移除剖面散射、毛孔采样与双粗糙度。High / Epic 允许实例独立开关 SSS、毛孔与皮脂。雨汗响应覆盖四档。各变体最终仅有一个原生 Substrate Slab 连到 Front Material。

第一人称预设 `MI_Preset_PBR_Skin_1PArms` 保留较清晰的毛孔和油光。第三人称预设 `MI_Preset_PBR_Skin_Character` 降低毛孔法线强度和油光偏移。两者均位于 `/TEShaderLibrary/PBR/Presets/`。发布预设的毛孔槽为平坦法线，美术可换入实际皮肤微法线。两套预设的基色覆盖均为线性 (0.47, 0.235, 0.155)，与内置剖面的表面反照率相配。

## 参数字典

颜色均为线性 RGB，顺序为 Unreal 实例面板的 Sort Priority。纹理默认值均在 `/TEShaderLibrary/_Core/Textures/`，基础与毛孔法线共用项目现有的 `T_Default_N`。ORM 的线性 R/G/B 分别为 AO、感知粗糙度、金属度，皮肤区域将 B 绘为 0。

| 分组 | 顺序 | 参数 | 母材质默认 | 用途 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Subsurface_SSS | 开 | 启用高档原生剖面 |
| 00_Global_Switches | 1 | bUse_Pore_Detail | 开 | 启用高档毛孔和皮脂调制 |
| 00_Global_Switches | 2 | bUse_Sweat_Response | 开 | 开启雨汗响应 |
| 01_Base_Skin | 10 | Base_BC | T_Default_White_BC | sRGB 基色 |
| 01_Base_Skin | 11 | Base_ORM | T_Default_ORM | 线性通道图 |
| 01_Base_Skin | 12 | Base_N | T_Default_N | 切线法线 |
| 01_Base_Skin | 20 | Base_UV_Tiling | 1 | 基础 UV0 等比平铺 |
| 01_Base_Skin | 30 | Base_Tint | (1,1,1,1) | 线性基色乘数 |
| 01_Base_Skin | 31 | Base_Roughness_Mult | 1 | ORM.G 乘数 |
| 01_Base_Skin | 32 | Base_Normal_Strength | 1 | 法线 XY 增益 |
| 02_SSS_And_Pore_Details | 10 | Pore_Detail_Normal | T_Default_N | 可平铺的毛孔微法线 |
| 02_SSS_And_Pore_Details | 20 | Pore_UV_Tiling | 45 | 相对原始 UV0 的倍率 |
| 02_SSS_And_Pore_Details | 30 | SSS_Opacity_Strength | 0.85 | [0,1]，绑定 SSS MFP Scale，缩放通道散射距离 |
| 02_SSS_And_Pore_Details | 31 | Pore_Normal_Strength | 0.45 | 微法线 XY 增益 |
| 02_SSS_And_Pore_Details | 32 | Micro_Oil_Roughness_Offset | −0.12 | 有符号油光粗糙度偏移 |
| 02_SSS_And_Pore_Details | 33 | Sweat_Intensity | 0.8 | [0,1]，局部汗湿和降雨敏感度 |

| 预设 | 基础粗糙度倍率 | SSS 强度 | 毛孔平铺 | 法线强度 | 油光偏移 | 汗湿 |
|---|---:|---:|---:|---:|---:|---:|
| 1PArms | 0.94 | 0.90 | 48 | 0.58 | −0.16 | 0.80 |
| Character | 1.04 | 0.80 | 35 | 0.30 | −0.09 | 0.55 |

## SSP_Default_Skin

`/TEShaderLibrary/_Core/SSP_Default_Skin` 使用 Burley 剖面与 Mean Free Path，Implementation 为 AFIS。母材质和启用散射的 Slab 同时绑定这个插件内置资产。1 个 UE 长度单位按 1 cm 解释。该单一剖面以 RGB 有效散射距离概括皮肤各深度的综合色响应。

| 剖面字段 | 数值 | 用途 |
|---|---|---|
| SurfaceAlbedo | (0.47, 0.235, 0.155) | 漫反射参考，生产皮肤基色应检查与之匹配程度 |
| MeanFreePathColor × MeanFreePathDistance | (1, 0.40, 0.22) × 0.26 cm | 供剖面使用的 RGB 平均自由程标尺，分别为 2.60、1.04、0.572 mm |
| WorldUnitScale | 1 | 世界单位标尺 |
| TransmissionTintColor | (1, 0.54, 0.37) | 背光透射偏暖 |
| Tint / BoundaryColorBleed | 白 / 白 | 保留剖面输出及边界颜色 |
| IOR / ScatteringDistribution | 1.4 / 0.93 | 透射折射率与散射方向性 |
| ExtinctionScale / DistanceScale / NormalScale | 1 / 1 / 0.08 | 透射衰减、距离和法线控制 |
| Roughness0 / Roughness1 / LobeMix | 0.75 / 1.30 / 0.85 | 原生剖面双高光参数 |

SSS_Opacity_Strength 缩放剖面平均自由程，表面保持不透明。以 0.85 为例，输入的 RGB 标尺约为 (2.21, 0.884, 0.486) mm。屏幕上的实际红晕宽度还受模型厚度、投影尺度、阴影、散射滤波和后处理影响。透射需要支持 Transmission 的灯光与阴影路径。

## 着色计算与双粗糙度

1. 基础表面使用 `C=saturate(BC*Tint)`、`r=saturate(ORM.g*Base_Roughness_Mult)`、`m=saturate(ORM.b)`。基础及细节法线均先缩放 XY 并归一化。皮肤介质采用 `F0=((1.4-1)/(1.4+1))²≈0.02778`，最终漫反射为 `Cwet*(1-m)`，反射为 `lerp(F0,Cwet,m)`。AO 独立输出。
2. 高档启用细节时，对基础与毛孔切线法线做重定向混合。令 `t=Nb+(0,0,1)`、`u=Nd*(-1,-1,1)`，结果为 `normalize(t*dot(t,u)/max(t.z,0.0001)-u)`。平坦微法线保持原始法线。单次毛孔采样同时供应法线和油光分布。
3. 令 `s=saturate(Sweat_Intensity)`、`g=saturate(MPC_Weather.Global_RainWetness)`。有效湿度 `w=s*lerp(0.30*s,1,g)`。晴天仍可用实例参数表现局部汗湿。复用 `Common/MF_Substrate_Wetness`，取 Porosity=0.30、Height=0、PuddleSharpness=1、PuddleRoughness=0.19。结果为 `Cwet=C*(1-0.195*w)`，`rw=lerp(r,0.19,w)`，`Nwet=normalize(lerp(N,(0,0,1),w))`。关闭时沿用干燥表面。
4. 复用 `Common/MF_Substrate_DualRoughness`。取 `wOil=saturate(0.27+0.55*length(Npore.xy))`、`rOil=saturate(rw+Micro_Oil_Roughness_Offset)`。无剖面、高档开启毛孔时，普通 Slab 的两个高光叶分别取 rw、rOil，权重为 1−wOil、wOil。粗略的引擎无关表达为 `fs=(1-wOil)*GGX(rw,F0)+wOil*GGX(rOil,F0)`。
5. 启用剖面后，UE 5.8 会从剖面重新派生双高光。此时先计算输入粗糙度 `rp=lerp(rw,rOil,wOil)`；关闭毛孔时取 `rp=rw`。剖面从 rp 和散射强度生成两个感知粗糙度。正常预设强度下，`r0=max(0.02,saturate(0.75*rp))`、`r1=saturate(1.30*rp)`，权重 0.15、0.85。散射强度接近零时，引擎把两项粗糙度倍率渐变至 1。由此，高档只开 SSS 时仍包含剖面的固有高光；毛孔开关单独控制额外采样、法线和皮脂调制。实现可对照本机 `Substrate/Substrate.ush` 与 `SubsurfaceProfileCommon.ush`。
6. Low / Medium 编译时直接选择普通 Slab，剖面、额外高光和毛孔查询均被裁剪。项目的 Substrate 总字节配置沿用引擎设置。材质包仍需携带剖面供高档使用。

## 跨引擎移植

| 模块 | Unity HDRP | CryEngine |
|---|---|---|
| 生效的 SSS 剖面 | Lit 的 Subsurface Scattering 类型绑定项目已注册的 Diffusion Profile。按目标版本单位换算 RGB scattering distance，校准 world scale 和 transmission tint；用 subsurface mask 与 thickness 区分散射和背光控制 | 使用目标分支 HumanSkin shader 和对应的 SSS 索引。以毫米尺度、相同球体及背光对照拟合散射和厚度响应 |
| 皮肤反射与油光 | 感知粗糙度转 `Smoothness=1−roughness`。需要双高光等价时，在着色路径按上式求值；常规单高光 Lit 可采用 rp 近似并标记误差 | 将 F0 转成目标的 specular 表达，粗糙度转换为目标 gloss；按 HumanSkin 可用参数映射两项高光，缺失时采用定制实现 |
| 毛孔、雨汗 | Shader Graph Sub Graph 或 HLSL 复用 RNM 与湿润公式，用全局值传入雨量、材质或实例覆盖输入汗湿 | 使用普通 detail normal 与材质参数，按目标切线基校正法线 Y。将雨量传入项目全局着色常量 |
| 低档回退 | 单独的低质量编译变体裁除 SSS 和 detail texture；独立测量前向或延迟渲染成本 | 低档生成参数选择普通不透明表面，编译剔除 SSS、毛孔与双高光 |
| 动画与坐标 | UV0/普通纹理；蒙皮与顶点变形由角色系统负责 | UV0/普通纹理；骨骼姿态与材质求值分离 |

移植验收以相同尺寸、曝光和入射角分别比对正面反照率、亮暗交界、背光透射、皮脂高光宽度和毛孔法线。UE 的 Slab 字节数属于 UE 渲染器的存储布局，其他引擎应分别计量。[Unity HDRP 材质类型](https://github.com/Unity-Technologies/Graphics/blob/master/Packages/com.unity.render-pipelines.high-definition/Documentation~/Material-Type.md) · [HDRP Diffusion Profile](https://docs.unity.cn/Packages/com.unity.render-pipelines.high-definition%408.1/manual/Diffusion-Profile.html) · [CryEngine Skin (SSS)](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/25534119)

## 工程验收与预算

D3D12 / SM6。每档编译母材质、两个预设和三个静态开关的全部八种组合。表中为两个预设的默认编译统计。指令数取引擎报告中各 Base Pass 像素变体的最大值。

| 画质 | Slab | B/px | 纹理采样 | 采样器 | Base Pass PS 指令 |
|---|---:|---:|---:|---:|---:|
| Low | 1 | 8 | 3 | 4 | 322 |
| Medium | 1 | 8 | 3 | 4 | 322 |
| High | 1 | 20 | 4 | 6 | 1158 |
| Epic | 1 | 20 | 4 | 6 | 1158 |

High / Epic 关闭 SSS 和毛孔后为 8 B/px，仅毛孔和皮脂为 16 B/px，仅剖面为 20 B/px。所有档位均为 1 Slab，编译错误、警告和 VT 查询均为 0。低档对相同雨汗状态切换 SSS 或毛孔时，全部编译统计一致。以上数据来自 RTX 5070 Ti 工作站，未测 RTX 3060 多角色场景的整帧耗时。

在 L_Lookdev_Master 比较了中央审查模型的干燥、SSS、独立油光偏移、毛孔与雨湿，另对校准球及 173.07 cm 比例人偶进行了渲染。厚校准球的 Transmission 开关差异接近重复截图波动。为隔离厚度和背光，临时复用同一校准球网格，压至 4.0 mm，使用白色点光源固定机位。薄样片开启透射后，固定区域 8-bit 显示 RGB 相对关闭时平均变化为 (+117.00, +71.75, +45.42)。这是显示图像差异，未换算为线性透射率。测试中使用了临时、可平铺的毛孔法线；发布预设继续绑定中性占位图。

扫描了 72 个插件内容包，外部出站依赖、内容蓝图、重定向器均为 0。14 个 Legacy 目录外的主工程资产包递归引用 Legacy 为 0。扫描按内容包统计，原生 /Script 模块另计。清理了 Env_Base 和 Cloth_Nylon 两个既有预设的显式引擎默认物理材质覆盖，以及零引用的旧法线重定向器。测试后四个地图包 SHA-256、19 个已加载 Actor 的变换、三个审查模型的材质槽及 MPC 雨量均已恢复核对。临时实例随独立编辑器退出释放，临时测试纹理包和测试 Actor 均已清理。

从项目根目录运行 `./Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Skin` 可重跑四档编译和依赖检查。

完整审计与参数面板（本地 `Saved/Reports/TEShaderLibrary/Skin/Audit.json`） · 皮肤表面对照（本地 `Saved/Reports/TEShaderLibrary/Skin/Skin-comparison.jpg`） · 背光与人偶对照（本地 `Saved/Reports/TEShaderLibrary/Skin/Skin-transmission.jpg`）
