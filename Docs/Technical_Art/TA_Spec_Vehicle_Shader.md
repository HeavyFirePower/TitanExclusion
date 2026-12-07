# 载具表面着色器移植规范

`/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Vehicle` 面向统一烘焙的载具外表面。在实例选择标准预设 `MI_Preset_PBR_Vehicle_Base` 或虚拟纹理预设 `MI_Preset_PBR_Vehicle_UDIM`。两者位于 `/TEShaderLibrary/PBR/Presets/`。开启剥落时，Low 和 Medium 在单个表面内混合，High 和 Epic 计算上漆面与露底面的独立闭包。关闭剥落时所有画质均走完整面漆的单闭包。World Position Offset 未连接。

## 贴图与坐标

所有默认贴图来自 `/TEShaderLibrary/_Core/Textures/`。BC 按 sRGB 解码，ORM 以线性 R/G/B 分别存储 AO、感知粗糙度、金属度，N 为切线空间法线。FeatureMask 按线性 R/G/B 分别存储露底、熏焦和积泥权重，A 预留。发光输入使用线性 RGB，配合标量亮度。基础表面、FeatureMask 和发光均有普通和 VT 两个类型匹配的参数。公共微细节法线始终为可平铺的普通纹理，能在完整车体上复用。

核心采样坐标为 `UV0 * Base_UV_Tiling`。UDIM 使用原始连续坐标，着色器不截断整数部分。对按块烘焙的大图保持倍率 1。使用标准 DCC 编号 `1001 + U + 10*V`，横向列索引为 0 至 9。按实际占用的 tile 导入各套贴图，模型 UV、朝向及相邻块边界须一致。静态载具的目标密度为 1024–1500 px/m，可驾驶主角载具为 20–50 px/cm；密度在模型与源图上决定。

## 参数字典

以下编号为实例面板 Sort Priority。同一语义的普通和 VT 插槽共享排序，仅当前静态采样分支参与着色。

| 分组 | 编号 | 参数 | 默认值及用途 |
|---|---:|---|---|
| 00_Global_Switches | 0 | bUse_UDIM_VT | 关闭。切换五种资产贴图的采样方式 |
| 00_Global_Switches | 1 | bUse_Paint_Peeling | 开启。按 R 露底并按画质选择闭包 |
| 00_Global_Switches | 2 | bUse_World_Mud_And_Scorch | 开启。按物体局部高度、B 与 G 叠加沉积物 |
| 00_Global_Switches | 3 | bUse_Detail_Normal | 开启。启用平铺微法线 |
| 00_Global_Switches | 4 | bUse_Emissive | 关闭。启用线性发光 |
| 01_Base_Armor | 10 | Base_BC / Base_BC_VT | 插件本地白色 sRGB |
| 01_Base_Armor | 11 | Base_ORM / Base_ORM_VT | 线性 (1, 128/255, 0) |
| 01_Base_Armor | 12 | Base_N / Base_N_VT | 中性切线法线 |
| 01_Base_Armor | 20 | Base_UV_Tiling | 1.0 |
| 01_Base_Armor | 30 | Base_Tint | 线性白色 |
| 01_Base_Armor | 31 | Base_Roughness_Mult | 1.0 |
| 01_Base_Armor | 32 | Base_Normal_Strength | 1.0 |
| 02_Armor_Peeling_And_Details | 10 | FeatureMask / FeatureMask_VT | 线性黑色，默认无剥落和沉积 |
| 02_Armor_Peeling_And_Details | 11 | Detail_Normal_Map | 中性法线 |
| 02_Armor_Peeling_And_Details | 20 | Detail_UV_Tiling | 15.0，直接乘 UV0 |
| 02_Armor_Peeling_And_Details | 30 | Undercoat_Tint | (0.38, 0.34, 0.27)，线性 |
| 02_Armor_Peeling_And_Details | 31 | Undercoat_Metallic | 0.85 |
| 02_Armor_Peeling_And_Details | 32 | Undercoat_Roughness | 0.35 |
| 02_Armor_Peeling_And_Details | 33 | Peeling_Edge_Sharpness | 3.0，以 0.5 为中心收窄剥落边界 |
| 02_Armor_Peeling_And_Details | 34 | Detail_Normal_Strength | 0.6 |
| 03_Mud_Scorch_And_Emissive | 10 | Emissive_Map / Emissive_Map_VT | 线性黑色 |
| 03_Mud_Scorch_And_Emissive | 30 | Mud_Tint | (0.09, 0.055, 0.032)，线性 |
| 03_Mud_Scorch_And_Emissive | 31 | Mud_Height_Threshold | 55 cm，相对该网格组件原点沿局部 +Z 测量 |
| 03_Mud_Scorch_And_Emissive | 32 | Mud_Intensity | 0.7 |
| 03_Mud_Scorch_And_Emissive | 33 | Mud_Roughness | 0.85 |
| 03_Mud_Scorch_And_Emissive | 34 | Scorch_Intensity | 0.65 |
| 03_Mud_Scorch_And_Emissive | 35 | Emissive_Color_Intensity | 1.0 |

## 求值与合成

1. 解码面漆表面。取 `C = saturate(Base_BC * Base_Tint)`，`m = ORM.b`，`r = saturate(ORM.g * Base_Roughness_Mult)`，AO 取 ORM.r。露底面采用独立的底漆颜色、金属度和粗糙度。
2. `Functions/Vehicle/MF_Vehicle_Paint_Exposure` 输出 `p = saturate((Feature.r - 0.5) * max(Sharpness, 1) + 0.5)`。p=0 完整覆盖，p=1 完全露底。各通道特征可以独立创作。
3. `Functions/Vehicle/MF_Vehicle_Grime_Coverage` 读取世界位置经逆组件变换得到的局部 z，单位为 cm。令 `w = max(0.25 * abs(H), 1)`，积泥 `d = saturate(B) * saturate(Mud_Intensity) * saturate(0.5 + (H-z)/w)`，熏焦 `s = saturate(G) * saturate(Scorch_Intensity)`。高低分支都对各自可见表面先加熏焦，再覆盖泥。分件使用各自的枢轴，需按分件坐标调整 H。
4. 两面各自更新 `C' = lerp(lerp(C, 0.12*C, s), Mud_Tint, d)`，`m' = m*(1-s)*(1-d)`，`r' = lerp(lerp(r, max(r,0.88), s), Mud_Roughness, d)`。开关关闭时取原始 C、m、r。得到 `Diffuse = C'*(1-saturate(m'))`，`F0 = lerp(0.04, C', saturate(m'))`。粗糙度使用感知空间数值。
5. 法线先缩放 XY 并归一化。启用细节时用重定向法线混合，令 `t = Nbase + (0,0,1)`、`u = Ndetail * (-1,-1,1)`，输出 `normalize(t * dot(t,u)/max(t.z,0.0001) - u)`。两面共享此法线。发光开启时每种表面的 Emissive Color 接入 `Emissive_Map.rgb * Emissive_Color_Intensity`，由 Substrate 合成可见表面辐射。
6. Low / Medium 对两面的 Diffuse、F0、r' 分别以 p 做线性插值并送入单个 Slab。High / Epic 将面漆 Slab 的覆盖率设为 `c=1-p`，以原生 Vertical Layer 叠到底漆 Slab 上，顶部厚度为 `0.008*c` cm。此厚度控制光学运算，轮廓与几何顶点保持原状。结果连接 Front Material。

## 移植映射

| 功能 | Unity URP / HDRP | CryEngine |
|---|---|---|
| 普通 PBR 与遮罩 | 封装为 Shader Graph Sub Graph / HLSL；按目标 Lit 入口写 Metallic、AO 和 Smoothness=1−r。需要精确低档融合时使用支持独立 diffuse/F0 的着色路径 | Illum 采用 diffuse/specular 工作流，将上式 Diffuse 和 F0 分别输入，包入目标 gloss 格式并对齐粗糙度曲线 |
| 高档剥落 | 保留两个表面及 c 的覆盖语义。双 BSDF 求值由目标渲染管线扩展实现；标准清漆近似需要单独对照露底与掠射角 | Illum 的 Blend Layer 支持遮罩混合；精确复刻受厚度影响的上下表面需要定制着色器 |
| 局部积泥 | Position/Object 使用目标引擎向上轴，统一米与厘米，沿用相同的高度衰减 | 用逆对象矩阵重建局部坐标，复用 Coverage 公式并校正模型轴与单位 |
| 微法线 / 发光 | Normal Unpack 后校正切线基及绿通道约定，再做 RNM；Emission 使用线性 HDR | 将细节图按目标 detail 格式重打包，或在自定义材质中直接做 RNM；发光映射到 Emittance |
| UDIM | 在目标版本支持的 VT 路径中按块送样；可移植后备方案为 tile 页表加 Texture2DArray，以整数 UV 查页、局部 UV 采样，并从原始 UV 传入导数 | 采用项目的页表/纹理数组，或按部件拆材质槽。流送、缺页和跨块过滤须独立验证 |
| 静态开关 / 质量 | 将五项特性映射为局部 shader keyword，在构建时保留实际使用的组合，按质量选择单/双表面 | 将特性映射到 Shader Generation Params，分别编译质量分支 |

移植表中的双表面和页表是实现建议。视觉回归应覆盖 R=0、R=1、半覆盖边界、局部高度渐变、跨 tile 接缝、掠射角和法线方向。[Unity 渲染管线比较](https://docs.unity3d.com/Manual/render-pipelines-feature-comparison.html) · [CryEngine Illum](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/29449070) · [CryEngine Detail Mapping](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/29449936)

## 实测预算与工程验收

UE 5.8、D3D12 / SM6。每档独立进程编译两个发布预设和五个静态开关的 32 种组合。下表为默认功能组合，Base Pass PS 取着色器映射中各 Base Pass 像素变体的最大指令数。VT 列为虚拟页栈数和虚拟查询估算数，纹理采样为引擎像素阶段估算。

| 画质 | 预设 | Slabs | B/px | 采样器 | 纹理采样 | VT 栈 / 查询 | Base Pass PS |
|---|---|---:|---:|---:|---:|---:|---:|
| Low | Base | 1 | 8 | 6 | 5 | 0 / 0 | 389 |
| Low | UDIM | 1 | 8 | 6 | 5 | 1 / 4 | 528 |
| Medium | Base | 1 | 8 | 6 | 5 | 0 / 0 | 389 |
| Medium | UDIM | 1 | 8 | 6 | 5 | 1 / 4 | 528 |
| High | Base | 2 | 44 | 7 | 5 | 0 / 0 | 2271 |
| High | UDIM | 2 | 44 | 7 | 5 | 1 / 4 | 2400 |
| Epic | Base | 2 | 44 | 7 | 5 | 0 / 0 | 2271 |
| Epic | UDIM | 2 | 44 | 7 | 5 | 1 / 4 | 2400 |

四档共 128 个开关组合均通过，材质编译错误与警告均为 0。Asset Registry 扫描插件的 64 个资产包，出站内容依赖、蓝图与重定向器均为 0。对 14 个 Legacy 目录外的主工程包执行反向可达性检查，递归命中 Legacy 的业务包为 0。引擎类所属的 /Script 模块按代码依赖计。四个既有预设曾显式指定引擎默认物理材质，已清空该覆盖并复核其父级和参数数据。

同机位在 L_Lookdev_Master 中逐项开关剥落、积泥/熏焦、微法线和发光，使用 FortStoneWall、MudPlaster 和共享噪波贴图。UDIM 对照使用共享噪波裁切的 3×2、六块 VT，临时把该遮罩也接入发光以便观察。静态预设使用本地占位图，各项对照使用瞬态实例。四个地图包 SHA-256、19 个已加载 Actor 的 Transform 及预览模型材质槽均与测试前一致。

本次使用 RTX 5070 Ti 编辑器统计。目标机 RTX 3060、1080p 多载具整帧 6.94 ms 为独立的场景计时指标。

从项目根目录运行 `./Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Vehicle` 可重跑四档编译与资产审计。

完整开关组合与依赖报告（本地 `Saved/Reports/TEShaderLibrary/Vehicle/Audit.json`） · Lookdev 同机位对照（本地 `Saved/Reports/TEShaderLibrary/Vehicle/Lookdev-comparison.jpg`）
