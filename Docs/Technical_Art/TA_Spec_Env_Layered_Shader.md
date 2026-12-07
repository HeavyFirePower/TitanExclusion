# M_Master_Substrate_Env 场景分层着色器技术白皮书

适用版本为 TitanExclusion 的 UE 5.8 场景母材质。运算使用线性 RGB、感知粗糙度、切线空间法线与厘米制世界坐标。美术以四个独立的顶点层开关和一行脏迹层勾选组织建筑材质。

## 表面计算顺序

```mermaid
flowchart LR
    B[01 基础表面] --> V[02 顶点层 1 到 4 顺序覆盖]
    G[03 共享边缘噪波纹理参数] --> V
    V --> D[04 UV1 UDIM 脏迹 1 到 4]
    D --> W[细节磨损与降雨]
    W --> M[05 双尺度世界宏观变化]
    M --> P[有界漫反射与界面 F0]
    P --> S[单个原生 Substrate Slab]
    S --> F[Front Material]
```

后绘制的活动层覆盖前一层。AO 经独立材质输入输出。结构开关、通道路由和采样保留在 Env 主图。主图调用 Common 中的高度遮罩与湿润函数，以及 Environment 中的全部八个函数。置换和 WPO 均断开。

## 函数目录与移植索引

```text
/TEShaderLibrary/PBR/Functions/
├── Common/
│   ├── MF_Substrate_DualRoughness
│   ├── MF_Substrate_HeightMask
│   ├── MF_Substrate_LayerInput
│   └── MF_Substrate_Wetness
└── Environment/
    ├── MF_Env_Detail_Normal
    ├── MF_Env_Dirt_Coverage
    ├── MF_Env_Fracture_Roughness
    ├── MF_Env_Layer_UV
    ├── MF_Env_Macro_Coordinates
    ├── MF_Env_Macro_Response
    ├── MF_Env_Surface_Decode
    └── MF_Env_Wear_Response
```

下表第一列可直接用作 UE 包路径。调用方按 Asset Registry 的直接包引用列出。Unity 两条渲染管线可共享同一套数学子图；涉及法线解码、世界坐标、流送或双高光波瓣时，在各自的着色目标完成适配。表中的 Sub Graph 和 HLSL 入口是移植建议名。CryEngine 列给出在目标分支表面着色器中接入这些计算的位置。[Unity Shader Graph Custom Function](https://docs.unity3d.com/Packages/com.unity.shadergraph@17.0/manual/Custom-Function-Node.html) · [CryEngine PBS 材质输入](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/44959244)

| UE 函数包路径 | 直接调用方 | Unity URP / HDRP 实现 | CryEngine 实现 |
|---|---|---|---|
| `/TEShaderLibrary/PBR/Functions/Common/MF_Substrate_DualRoughness` | 当前无调用方 | `DualRoughness` Sub Graph 输出第二粗糙度与波瓣权重。使用能独立表达两组粗糙度的光照实现。 | 在支持双波瓣的 BRDF 中传入第二粗糙度和混合权重，匹配掠射角高光。 |
| `/TEShaderLibrary/PBR/Functions/Common/MF_Substrate_HeightMask` | Env | `HeightMask` HLSL Include 经 Custom Function 输出覆盖率、接触 AO 因子和断面带权重。 | 在逐层插值前运行同一函数，三个输出分别送入表面混合、环境遮蔽与断面粗糙度。 |
| `/TEShaderLibrary/PBR/Functions/Common/MF_Substrate_LayerInput` | 当前无调用方 | `LayerInput` Sub Graph 保留纹理对象、中心 UV 变换、ORM 范围重映射、染色与法线强度五类输入。 | 在道具表面采样函数内完成 UV 变换与三图解包，输出颜色、AO、粗糙度、金属度和切线法线。 |
| `/TEShaderLibrary/PBR/Functions/Common/MF_Substrate_Wetness` | Env | `Wetness` Sub Graph 接收全局雨量和局部湿度，输出变暗颜色、湿态粗糙度和积水法线；主图另算湿态 F0。 | 从场景常量传入降雨，按孔隙率与高度代理计算吸水和积水，再连接界面反射计算。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Detail_Normal` | Env | `DetailNormal` HLSL Include 接收已解码的法线，以覆盖率和强度缩放细节，再执行重定向与归一化。 | 在切线空间混合后才转到世界空间，保证覆盖为 0 时恢复前一层法线。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Dirt_Coverage` | Env | `DirtCoverage` Sub Graph 接收选通后的标量遮罩、强度、对比度与抖动，保留钳制顺序。 | 在 UDIM 页采样与通道归约之后计算覆盖率，供颜色、粗糙度和法线共用。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Fracture_Roughness` | Env | `FractureRoughness` Sub Graph 对感知粗糙度加断面带偏移并钳制，在 Lit 端转换为 Smoothness。 | 在粗糙度域叠加断面带，最后执行一次光滑度转换。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Layer_UV` | Env | `LayerUV` Sub Graph 以 0.5 为中心做等比平铺，将同一 UV 输出给 BC、ORM、N。 | 在三图查找前计算中心缩放坐标，保持现有平铺相位。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Macro_Coordinates` | Env | `MacroCoordinates` Sub Graph 输入绝对世界坐标，转为厘米与 UE 上轴后输出双尺度二维坐标。 | 在同一世界原点和单位下构造 (x+y,z)，分别除以大、中尺度，供解析噪波使用。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Macro_Response` | Env | `MacroResponse` Sub Graph 消费两个已算好的噪波值，输出调制后的颜色与粗糙度。 | 在最终表面阶段按 0.65 / 0.35 混合两个频带，再调制明暗、色调与粗糙度。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Surface_Decode` | Env | `SurfaceDecode` Sub Graph 接收已采样 BC、ORM、N，执行染色、粗糙度乘数与法线归一化。 | 将 ORM 的 R/G/B 映射到 AO、粗糙度、金属度，保留显式的导体色与漫反射计算。 |
| `/TEShaderLibrary/PBR/Functions/Environment/MF_Env_Wear_Response` | Env | `WearResponse` Sub Graph 接收已采样的细节法线、曲率、边缘色及粗糙度目标，输出磨损后的表面。 | 复用主图的细节法线样本，在湿润计算前按曲率叠加边缘色、粗糙度与切线法线。 |

## 面板与静态变体

| 参数组 | 使用方式 |
|---|---|
| 00_Global_Switches | 优先级 0–3 为 bUse_Layer1 至 4，4 为 bUse_DirtMask，5 为 Active_Dirt_Layers，6–9 依次为 BreakupNoise、Detail_EdgeWear、Wetness、WorldMacro 总开关 |
| 01_Base_Layer | BC、ORM、N 位于 10、11、12，UV_Tiling 在 20，Tint、Roughness_Mult、Normal_Strength 位于 30–32 |
| 02_Vertex_Layer_01 至 04 | 每层的 Vertex_Channel / Noise_Channel 位于 0、1，纹理三件套位于 10–12，表面和噪波的平铺倍率位于 20、21。阈值、对比度、破碎强度和断面强度位于 30–33，染色、粗糙度和法线强度位于 40–42 |
| 03_Global_Breakup_Noise | Global_BreakupNoise_Mask 与 Global_Noise_Tiling，实例可以覆盖噪波图。各层用 UV0 与独立倍率读取 |
| 04_DirtMask_Main | DirtMask_VT 与 DirtMask_UV_Scale。缩放整套连续 UV1，包括瓦片整数地址。使用已绘制的建筑 UDIM 时保留 1 |
| 04_DirtMask_Layer_01 至 04 | Channel、UseTexture、Detail_BC、Detail_N、UV_Tiling、Tint、Intensity、Breakup、Roughness |
| 05_World_Macro_Variation | 两个尺度默认 800 / 250 cm，明暗强度 0.15、粗糙度偏移 0.12、色调 (0.85, 0.82, 0.78) |

四个原生顶点层开关裁掉对应子表达式。局部 Vertex_Channel、DirtMask 的 Channel 对选中的分量求和并钳制，Noise_Channel 对选中分量求平均。活动的路由至少选择一项。

Active_Dirt_Layers 的 RGBA 表示启用第 1、2、3、4 层，与各层从 VT 选择的源通道相互独立。原生 Static Component Mask 对常量 (1,2,4,8) 抽取所选分量，再与同宽全 1 向量做点积。第 i 位为 `floor(word / 2^i) % 2`。外层静态开关关闭时编译为常量 0，允许总掩码全空。外层开启时至少选一层。解码后的常量经数值 If 选择数据支路，原生静态选择所形成的不同着色器变体可供编译器折叠。UE 报告的纹理采样估算累计表达式数，不能据此声称每关闭一位就减少两个采样。使用全局开关可完全剔除该系统。

## 可移植数学

以下 sat 为限制到 [0,1]，所有颜色混合均在线性空间执行。

**基础采样与物理量。** 等比 UV 围绕原有中心缩放以保持已有平铺相位。每个活动表面执行下式。

```text
uv = (uv0 - 0.5) * UV_Tiling + 0.5
C = sat(sampleBC(uv) * Tint)
AO = sat(ORM.r)
r = sat(ORM.g * max(0, Roughness_Mult))
m = sat(ORM.b)
N = normalize(float3(decodedNormal.xy * Normal_Strength, max(decodedNormal.z, 0.0001)))
```

**高度、噪波与断面。** 令 v 为选定顶点色之和的饱和值；噪波采样坐标为 UV0 乘全局及局部倍率。关掉噪波时 n=0，开启时 n 为所选分量的平均值减固定中点 0.218。该中点沿用当前墙体校准。高度代理来自该层解包后的粗糙度。粗糙度的美术调整也会移动高度混合边界。

```text
h     = 0.5 - sat(r_layer)
alpha = sat(0.5 + max(0,Blend_Contrast) *
        (v - Blend_Threshold + max(0,Edge_Breakup) *
        (0.381966*h + 0.618034*n*4*v*(1-v))))
w     = sat(Edge_Wear_Intensity)
x     = (alpha - 0.5)/0.24 + 1
aoFac = 1 - 0.6*w*smoothstep(0,0.72,x)*(1-smoothstep(0.72,1,x))
band  = (1 - smoothstep(0,0.24,abs(alpha-0.5))) * w
AOout = mix(AOprev, AOlayer, alpha) * aoFac
rOut  = sat(mix(rPrev, rLayer, alpha) + 0.30 * band)
```

**脏迹。** 一次共享的 Virtual Linear Color 查找提供完整 RGBA。祖材质仅持有插件内 T_Default_VT_Mask。每层令 b=sat(Breakup)，对比度为 0.5+1.5b，微颗粒振幅为 0.7b。先求 `c=sat((sumSat−0.5)*contrast+0.5)`，再求 `a=sat(c+dither*0.32*4*c*(1-c))*sat(Intensity)`。dither 来自两组经屏幕导数衰减的世界位置正弦，固定强度 0.15。覆盖端点保持稳定。

模式 A 在旋转的高频 UV0 网格内平滑插值四角哈希，对颗粒执行像素足迹衰减。目标 C 为 Tint*(1+0.5g)，r 为 sat(Roughness+0.12g)。模式 B 在 High/Epic 且 UseTexture 开启时用 UV0*Tiling 采样细节 BC、N。目标 C 为 BC*Tint，r 为 sat(Roughness+0.18*(1−sat(luminance(BC))))。按 a 混合后对细节法线按覆盖率重定向，最终归一化。Low/Medium 使用模式 A。

**宏观变化。** p=(world.x+world.y, world.z)。在 p/Large 与 p/Medium 分别对四格角正弦哈希做双线性平滑插值，格内权重为 f²(3−2f)。两个频带复用数学实现，纹理读取为零。投影在沿 (1,−1,0) 方向存在退化，应在斜墙上实际评估。设 t=sat(0.65L+0.35M)，q=2t−1。线性颜色乘 (1+Intensity*q) 和 mix(1,Tint,Intensity*t)，粗糙度输出 sat(r+q*Offset)。远距或大世界移植应检查哈希精度和时间稳定性。

## Substrate 输入与物理边界

逐层分别积累 C、m 与导体项 S=C*m，对三个量使用相同覆盖权重。这样保留了两种基材之间的反射色差，避免先平均 C 和 m 再相乘引入交叉项。每个开启的电介质脏迹层使底层透出比例 T 乘 (1−a)。令 M=sat(m*T)、Cpre 为叠加脏迹后的颜色、Cfinal 为经过磨损、润湿和宏观变化的颜色。以下运算逐通道执行。

```text
share   = sat(S*T / max(Cpre, 0.00001))
Sfinal  = min(M, sat(Cfinal)*share)
Diffuse = min(1-M, max(0, sat(Cfinal)-Sfinal))
F0      = sat(Sfinal + (1-M)*Fd)
```

干电介质 Fd=0.04。High/Epic 的湿润分支把 Fd 按全局雨量插向空气/水界面 ((1.333−1)/(1.333+1))² ≈ 0.02037，同时令多孔表面变暗、低洼变平滑，并使选中的法线朝平坦水面过渡。Low/Medium 使用干态 Fd。切线法线在进入 Slab 前显式归一化。Slab 使用上述 DiffuseAlbedo、F0、感知粗糙度和法线，直接输出 Front Material。各参数有界，角度相关的菲涅尔及着色由引擎原生 BSDF 处理。

一个有效粗糙度和法线只描述单个波瓣。真实清水覆盖金属的多次界面反射、双峰粗糙度分布以及各种入射角下的材料混合，无法由这一预算精确表示。8 B 是本工程编译的 Substrate 表面数据大小，完整场景帧时间须单独测量。

## 纹理与移植

| 资源 | 数据合同 |
|---|---|
| BC | sRGB 解码为线性 RGB，金属表面基色给出导体反射色 |
| ORM | 线性数据，R 遮蔽、G 感知粗糙度、B 金属度 |
| N | BC5 切线法线。DirectX −Y 和 OpenGL +Y 之间翻转一次绿色通道，编码域为 1−G，有符号域为 −Ny。同时核对切线副法线手性 |
| DirtMask_VT | 建筑 Kit 使用 UV1 连续 UDIM 地址。先求 tile=floor(UV)，标准非负格的瓦片号为 1001+x+10y，再访问页内坐标。使用数组后端时跨页保留梯度与 mip 边框 |
| Global_BreakupNoise_Mask | 线性可平铺纹理。既有 4096² 业务图 R/G/B 均值约 0.218/0.222/0.214，64 texel 水平间隔下 R 变化最缓、G 居中、B 最细，频率次序属于这张图。Adobe DirtMask 的 A 未绘制 |

| 接口 | Unity HDRP / URP | CryEngine |
|---|---|---|
| 材质输入 | 使用可接收显式 specular 的 Lit 工作流或定制目标，保留 Diffuse、F0、Normal、Smoothness=1−r。仅用 metallic 工作流会丢失独立的湿态 F0 | 将线性 Diffuse、彩色 Specular 和 1−r 送入项目分支的 PBS 接口，先检查资源编译器对各通道的转换 |
| 静态路由 | 用本地着色器关键词或材质变体生成常量掩码，烘焙实际使用的图层组合。结构裁剪放在纹理查找之前 | 在材质特性组合中编码层启用位和通道路由，检查目标后端的着色器缓存和最终指令 |
| UDIM | HDRP SVT 可接收虚拟纹理栈。原始 UDIM 集须按目标导入工具转换。URP 或无 SVT 的平台可用 Texture2DArray、瓦片表与显式梯度 | 按项目流送后端使用纹理数组或带边框的图集，每个瓦片保留页选择和 mip 查找 |
| 世界坐标 | 使用绝对位置并统一米与厘米，转换上轴后再投影 | 转成同一世界坐标与尺度，UV 索引、切线与顶点色以测试模型核验 |

接口参考见 [Epic Substrate](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-substrate-materials-in-unreal-engine)、[Unity SVT](https://docs.unity3d.com/6000.0/Documentation/Manual/svt-requirements-compatibility.html) 与 [CryEngine PBS](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/44959244)。

## 验收口径

以固定相机在 Lookdev 审查台渲染三套现有实例。对实例的纹理绑定、有效标量和静态开关逐项读取，对多对一映射单独统计误差。旧粗糙度为 lo+(hi−lo)G，新值为 sat(kG)。按各 ORM 导出的源像素 G 直方图，分段求使均方误差最小的非负 k。此指标评估源图上的粗糙度响应，实际屏幕差异还含法线、覆盖边缘与光照影响。

每档检查已完成的 D3D12/SM6 shader map、Single Slab、字节数和 Base Pass PS 指令，并审计 Asset Registry 的软、硬及管理包关系。脚本类包单列为引擎代码类型。内容引用禁止出插件，业务资产也不得递归到 Legacy。144 FPS 对应整帧 6.94 ms，需用 RTX 3060 12 GB 的代表性建筑群对 CPU 和 GPU 帧时间分别取样。着色器指令与 8 B 表面预算只覆盖其中部分成本。


## 磁盘参数字典

下表从重新加载的母材质表达式读取。跨材质的 MPC 雨量独立于实例的 118 个参数。

| 组 | 顺序 | 参数 | 类型 | 默认值 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | `bUse_Layer1` | static_switch | False |
| 00_Global_Switches | 1 | `bUse_Layer2` | static_switch | False |
| 00_Global_Switches | 2 | `bUse_Layer3` | static_switch | False |
| 00_Global_Switches | 3 | `bUse_Layer4` | static_switch | False |
| 00_Global_Switches | 4 | `bUse_DirtMask` | static_switch | False |
| 00_Global_Switches | 5 | `Active_Dirt_Layers` | mask | R |
| 00_Global_Switches | 6 | `bUse_BreakupNoise` | static_switch | False |
| 00_Global_Switches | 7 | `bUse_Detail_EdgeWear` | static_switch | False |
| 00_Global_Switches | 8 | `bUse_Wetness` | static_switch | False |
| 00_Global_Switches | 9 | `bUse_WorldMacro` | static_switch | False |
| 01_Base_Layer | 10 | `Base_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 01_Base_Layer | 11 | `Base_ORM` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 01_Base_Layer | 12 | `Base_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 01_Base_Layer | 20 | `Base_UV_Tiling` | scalar | 1 |
| 01_Base_Layer | 30 | `Base_Tint` | vector | (1, 1, 1, 1) |
| 01_Base_Layer | 31 | `Base_Roughness_Mult` | scalar | 1 |
| 01_Base_Layer | 32 | `Base_Normal_Strength` | scalar | 1 |
| 02_Vertex_Layer_01 | 0 | `Layer1_Vertex_Channel` | mask | R |
| 02_Vertex_Layer_01 | 1 | `Layer1_Noise_Channel` | mask | R |
| 02_Vertex_Layer_01 | 10 | `Layer1_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 02_Vertex_Layer_01 | 11 | `Layer1_ORM` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 02_Vertex_Layer_01 | 12 | `Layer1_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 02_Vertex_Layer_01 | 20 | `Layer1_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_01 | 21 | `Layer1_Noise_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_01 | 30 | `Layer1_Blend_Threshold` | scalar | 0.5 |
| 02_Vertex_Layer_01 | 31 | `Layer1_Blend_Contrast` | scalar | 6 |
| 02_Vertex_Layer_01 | 32 | `Layer1_Edge_Breakup` | scalar | 0.180902 |
| 02_Vertex_Layer_01 | 33 | `Layer1_Edge_Wear_Intensity` | scalar | 0 |
| 02_Vertex_Layer_01 | 40 | `Layer1_Tint` | vector | (1, 1, 1, 1) |
| 02_Vertex_Layer_01 | 41 | `Layer1_Roughness_Mult` | scalar | 1 |
| 02_Vertex_Layer_01 | 42 | `Layer1_Normal_Strength` | scalar | 1 |
| 02_Vertex_Layer_02 | 0 | `Layer2_Vertex_Channel` | mask | G |
| 02_Vertex_Layer_02 | 1 | `Layer2_Noise_Channel` | mask | R |
| 02_Vertex_Layer_02 | 10 | `Layer2_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 02_Vertex_Layer_02 | 11 | `Layer2_ORM` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 02_Vertex_Layer_02 | 12 | `Layer2_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 02_Vertex_Layer_02 | 20 | `Layer2_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_02 | 21 | `Layer2_Noise_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_02 | 30 | `Layer2_Blend_Threshold` | scalar | 0.5 |
| 02_Vertex_Layer_02 | 31 | `Layer2_Blend_Contrast` | scalar | 6 |
| 02_Vertex_Layer_02 | 32 | `Layer2_Edge_Breakup` | scalar | 0.180902 |
| 02_Vertex_Layer_02 | 33 | `Layer2_Edge_Wear_Intensity` | scalar | 0 |
| 02_Vertex_Layer_02 | 40 | `Layer2_Tint` | vector | (1, 1, 1, 1) |
| 02_Vertex_Layer_02 | 41 | `Layer2_Roughness_Mult` | scalar | 1 |
| 02_Vertex_Layer_02 | 42 | `Layer2_Normal_Strength` | scalar | 1 |
| 02_Vertex_Layer_03 | 0 | `Layer3_Vertex_Channel` | mask | B |
| 02_Vertex_Layer_03 | 1 | `Layer3_Noise_Channel` | mask | R |
| 02_Vertex_Layer_03 | 10 | `Layer3_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 02_Vertex_Layer_03 | 11 | `Layer3_ORM` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 02_Vertex_Layer_03 | 12 | `Layer3_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 02_Vertex_Layer_03 | 20 | `Layer3_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_03 | 21 | `Layer3_Noise_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_03 | 30 | `Layer3_Blend_Threshold` | scalar | 0.5 |
| 02_Vertex_Layer_03 | 31 | `Layer3_Blend_Contrast` | scalar | 1 |
| 02_Vertex_Layer_03 | 32 | `Layer3_Edge_Breakup` | scalar | 0.180902 |
| 02_Vertex_Layer_03 | 33 | `Layer3_Edge_Wear_Intensity` | scalar | 0 |
| 02_Vertex_Layer_03 | 40 | `Layer3_Tint` | vector | (1, 1, 1, 1) |
| 02_Vertex_Layer_03 | 41 | `Layer3_Roughness_Mult` | scalar | 1 |
| 02_Vertex_Layer_03 | 42 | `Layer3_Normal_Strength` | scalar | 1 |
| 02_Vertex_Layer_04 | 0 | `Layer4_Vertex_Channel` | mask | A |
| 02_Vertex_Layer_04 | 1 | `Layer4_Noise_Channel` | mask | R |
| 02_Vertex_Layer_04 | 10 | `Layer4_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 02_Vertex_Layer_04 | 11 | `Layer4_ORM` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 02_Vertex_Layer_04 | 12 | `Layer4_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 02_Vertex_Layer_04 | 20 | `Layer4_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_04 | 21 | `Layer4_Noise_UV_Tiling` | scalar | 1 |
| 02_Vertex_Layer_04 | 30 | `Layer4_Blend_Threshold` | scalar | 0.5 |
| 02_Vertex_Layer_04 | 31 | `Layer4_Blend_Contrast` | scalar | 1 |
| 02_Vertex_Layer_04 | 32 | `Layer4_Edge_Breakup` | scalar | 0.180902 |
| 02_Vertex_Layer_04 | 33 | `Layer4_Edge_Wear_Intensity` | scalar | 0 |
| 02_Vertex_Layer_04 | 40 | `Layer4_Tint` | vector | (1, 1, 1, 1) |
| 02_Vertex_Layer_04 | 41 | `Layer4_Roughness_Mult` | scalar | 1 |
| 02_Vertex_Layer_04 | 42 | `Layer4_Normal_Strength` | scalar | 1 |
| 03_Global_Breakup_Noise | 10 | `Global_BreakupNoise_Mask` | texture | /TEShaderLibrary/_Core/Textures/T_Default_ORM |
| 03_Global_Breakup_Noise | 20 | `Global_Noise_Tiling` | scalar | 1 |
| 04_DirtMask_Main | 10 | `DirtMask_VT` | texture | /TEShaderLibrary/_Core/Textures/T_Default_VT_Mask |
| 04_DirtMask_Main | 20 | `DirtMask_UV_Scale` | scalar | 1 |
| 04_DirtMask_Layer_01 | 0 | `DirtMask_Layer1_Channel` | mask | R |
| 04_DirtMask_Layer_01 | 1 | `bDirtMask_Layer1_UseTexture` | static_switch | False |
| 04_DirtMask_Layer_01 | 10 | `DirtMask_Layer1_Detail_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 04_DirtMask_Layer_01 | 12 | `DirtMask_Layer1_Detail_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 04_DirtMask_Layer_01 | 20 | `DirtMask_Layer1_UV_Tiling` | scalar | 2 |
| 04_DirtMask_Layer_01 | 30 | `DirtMask_Layer1_Tint` | vector | (0.09, 0.065, 0.04, 1) |
| 04_DirtMask_Layer_01 | 31 | `DirtMask_Layer1_Intensity` | scalar | 0.5 |
| 04_DirtMask_Layer_01 | 32 | `DirtMask_Layer1_Breakup` | scalar | 0.4 |
| 04_DirtMask_Layer_01 | 33 | `DirtMask_Layer1_Roughness` | scalar | 0.85 |
| 04_DirtMask_Layer_02 | 0 | `DirtMask_Layer2_Channel` | mask | G |
| 04_DirtMask_Layer_02 | 1 | `bDirtMask_Layer2_UseTexture` | static_switch | False |
| 04_DirtMask_Layer_02 | 10 | `DirtMask_Layer2_Detail_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 04_DirtMask_Layer_02 | 12 | `DirtMask_Layer2_Detail_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 04_DirtMask_Layer_02 | 20 | `DirtMask_Layer2_UV_Tiling` | scalar | 2 |
| 04_DirtMask_Layer_02 | 30 | `DirtMask_Layer2_Tint` | vector | (0.09, 0.065, 0.04, 1) |
| 04_DirtMask_Layer_02 | 31 | `DirtMask_Layer2_Intensity` | scalar | 0.5 |
| 04_DirtMask_Layer_02 | 32 | `DirtMask_Layer2_Breakup` | scalar | 0.4 |
| 04_DirtMask_Layer_02 | 33 | `DirtMask_Layer2_Roughness` | scalar | 0.85 |
| 04_DirtMask_Layer_03 | 0 | `DirtMask_Layer3_Channel` | mask | B |
| 04_DirtMask_Layer_03 | 1 | `bDirtMask_Layer3_UseTexture` | static_switch | False |
| 04_DirtMask_Layer_03 | 10 | `DirtMask_Layer3_Detail_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 04_DirtMask_Layer_03 | 12 | `DirtMask_Layer3_Detail_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 04_DirtMask_Layer_03 | 20 | `DirtMask_Layer3_UV_Tiling` | scalar | 2 |
| 04_DirtMask_Layer_03 | 30 | `DirtMask_Layer3_Tint` | vector | (0.09, 0.065, 0.04, 1) |
| 04_DirtMask_Layer_03 | 31 | `DirtMask_Layer3_Intensity` | scalar | 0.5 |
| 04_DirtMask_Layer_03 | 32 | `DirtMask_Layer3_Breakup` | scalar | 0.4 |
| 04_DirtMask_Layer_03 | 33 | `DirtMask_Layer3_Roughness` | scalar | 0.85 |
| 04_DirtMask_Layer_04 | 0 | `DirtMask_Layer4_Channel` | mask | A |
| 04_DirtMask_Layer_04 | 1 | `bDirtMask_Layer4_UseTexture` | static_switch | False |
| 04_DirtMask_Layer_04 | 10 | `DirtMask_Layer4_Detail_BC` | texture | /TEShaderLibrary/_Core/Textures/T_Default_White_BC |
| 04_DirtMask_Layer_04 | 12 | `DirtMask_Layer4_Detail_N` | texture | /TEShaderLibrary/_Core/Textures/T_Default_Normal |
| 04_DirtMask_Layer_04 | 20 | `DirtMask_Layer4_UV_Tiling` | scalar | 2 |
| 04_DirtMask_Layer_04 | 30 | `DirtMask_Layer4_Tint` | vector | (0.09, 0.065, 0.04, 1) |
| 04_DirtMask_Layer_04 | 31 | `DirtMask_Layer4_Intensity` | scalar | 0.5 |
| 04_DirtMask_Layer_04 | 32 | `DirtMask_Layer4_Breakup` | scalar | 0.4 |
| 04_DirtMask_Layer_04 | 33 | `DirtMask_Layer4_Roughness` | scalar | 0.85 |
| 05_World_Macro_Variation | 30 | `WorldMacro_Scale_Large` | scalar | 800 |
| 05_World_Macro_Variation | 31 | `WorldMacro_Scale_Medium` | scalar | 250 |
| 05_World_Macro_Variation | 32 | `WorldMacro_Albedo_Intensity` | scalar | 0.15 |
| 05_World_Macro_Variation | 33 | `WorldMacro_Roughness_Offset` | scalar | 0.12 |
| 05_World_Macro_Variation | 34 | `WorldMacro_Tint` | vector | (0.85, 0.82, 0.78, 1) |

## 本次实测

| 读回对象 / 组合 | Low | Medium | High | Epic |
|---|---:|---:|---:|---:|
| M_Master_Substrate_Env | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 |
| MI_Preset_PBR_Env_Base | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 |
| MI_Preset_PBR_Env_Metal | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 4 / 338 | 4 / 4 / 338 |
| MI_Adobe_Wall_02 | 9 / 8 / 570 | 9 / 8 / 570 | 9 / 8 / 570 | 9 / 8 / 570 |
| dirt-off-empty | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 | 4 / 3 / 322 |
| dirt-R | 5 / 4 / 457 | 5 / 4 / 457 | 6 / 12 / 453 | 6 / 12 / 453 |
| dirt-G | 5 / 4 / 457 | 5 / 4 / 457 | 6 / 12 / 453 | 6 / 12 / 453 |
| dirt-B | 5 / 4 / 456 | 5 / 4 / 456 | 6 / 12 / 453 | 6 / 12 / 453 |
| dirt-A | 5 / 4 / 456 | 5 / 4 / 456 | 6 / 12 / 453 | 6 / 12 / 453 |
| dirt-GB | 5 / 4 / 479 | 5 / 4 / 479 | 6 / 12 / 496 | 6 / 12 / 496 |
| dirt-RGBA | 5 / 4 / 524 | 5 / 4 / 524 | 6 / 12 / 582 | 6 / 12 / 582 |
| macro-on | 4 / 3 / 372 | 4 / 3 / 372 | 4 / 3 / 372 | 4 / 3 / 372 |
| vertex-one | 7 / 6 / 368 | 7 / 6 / 368 | 7 / 6 / 368 | 7 / 6 / 368 |
| all | 18 / 20 / 843 | 18 / 20 / 843 | 19 / 29 / 938 | 19 / 29 / 938 |

单元格从左至右为采样器使用数、估算纹理采样次数、已编译 Base Pass 像素着色器的最大指令数。四档各 14 项均通过，着色器告警为 0，每项均为 1 Slab / 8 B。High/Epic 可复用同一份默认质量资源。全开测试在母材质默认占位图上进行。

Lookdev 的预设基材、预设金属和 Adobe 墙体实例均挂到中央审查模型上临时渲染。RGB 墙体的有效总掩码为 7，第四层禁用。其原先全空的第四层局部输入选择器已设为 R 以适配原生编译，A 保持未选。数值 If 的可见性分析还会在实例面板列出部分未选脏迹子层参数。

本工程工具目录提供一键只读验收入口。它依赖 UE 5.8 编辑器及工作站上的 TELookTools 离线审计模块，可用 -Editor 和 -AuditPlugin 指定安装位置。工具只在内存中创建测试变体。

[一键质检](../../Tools/TechnicalArt/VerifyEnvShader.ps1) · 四档原始统计与迁移误差（本地 `Saved/Reports/TEShaderLibrary/Env-Slim/Audit.json`） · Lookdev 同机位对照（本地 `Saved/Reports/TEShaderLibrary/Env-Slim/Lookdev-comparison.jpg`）
