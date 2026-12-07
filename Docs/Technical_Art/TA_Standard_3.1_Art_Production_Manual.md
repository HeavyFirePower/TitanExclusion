# 3.1 《泰坦禁区 (TitanExclusion)》3A 美术生产与技术验收标准手册

**插件学习与使用（本地工作区）** · [十个插件的架构、接入与验证关卡](Plugins/00_Plugin_Architecture_Index.md)。第十个插件 TEWeaponModularity 提供七槽装配、属性聚合与显示组件桥接。第 8 节记录此前九个插件的封版接口，新增插件的跨模块示例见索引第 10 册。

**v1.0 封版全量版 · 2026-12-07**  
适用于 UE 5.8 项目中新建、迁移和重制的美术资产。第 5 节列出生产允许的母材质与实包预算，第 8 节说明九个插件之间的数据归属，第 9 节给出 Blender、源图质检与 UE 的提交顺序。配套清单为 `Y:\Docs\Technical_Art\TA_Checklist_3.2_Asset_Submission.md`。

## 1. 封版范围与性能门禁

`TEShaderLibrary-v1.0` 覆盖八组业务体系。Env、Prop、Weapon、Vehicle、Cloth、Skin、Glass 各有一份母材质，第八组包含 Decal 和 Foliage。合计 9 份 PBR 母材质、16 个函数、15 个发布预设。2026-12-07 增补第九组 Landscape 后，当前合计 10 份母材质、17 个函数、16 个标准预设。插件虚拟根为 `/TEShaderLibrary/`。九个独立插件中，TEShaderLibrary 提供封版内容与编辑器工具，TETechnicalArt 为不含内容的 Editor 模块，天气、碰撞反馈、水体和四个第一人称系统均为 Runtime。外部 TitanExclusion-Tools 在 DCC 与源图阶段执行检查。生产表面父材质清单共 15 份。后处理、粒子、校准场景辅助材质按各自专用接口验收。

目标机为 **RTX 3060 12 GB，原生 1920 × 1080，144 FPS，整帧 ≤ 6.94 ms**。首个标准实机测试关卡（Vertical Slice）搭建完成后，在代表性镜头、实际内容密度及交付画质下测量整帧，同时记录 Game、Render、GPU 时间、采样区间、镜头和慢帧。报告需注明渲染比例及超分设置，能按相同条件重放。本次封版的 D3D12/SM6 编译与 Lookdev 在 RTX 5070 Ti 完成；RTX 3060 真机计时列为后续性能门禁。

## 2. 工程目录、依赖与命名

**所有权与目录。** 插件的 `PBR/Masters`、`PBR/Functions`、`PBR/Presets` 和 `_Core` 由技术美术维护。业务资产在 `/Game/` 下从发布预设派生 MI，仅覆盖暴露参数。按品类和对象建立资产目录，网格直接放对象目录，MI 和贴图分别放在该目录的 `Materials/` 与 `Textures/`。禁止为交付资产新建 `Meshes/` 子目录。例如 `/Game/Environment/Architecture/Adobe/SM_Adobe_Wall_02`。封版 Lookdev 已有内部资产路径沿用原址。

**依赖边界。** TEShaderLibrary 内容包的硬、软及管理依赖只指向插件自身；原生类所属 `/Script/` 作为代码模块计。内置贴图从 `/TEShaderLibrary/_Core/Textures/` 选用，如 `T_Default_White_BC`、`T_Default_Black`、`T_Default_ORM`、`T_Default_N`、`T_Default_VT_Mask`；天气和皮肤剖面分别取 `_Core/MPC_Weather` 和 `_Core/SSP_Default_Skin`。TEShaderLibrary 外部出站内容依赖为 0。九个插件均要求违规外部内容依赖、内容蓝图、重定向器为 0，材质图不可达表达式为 0。运行时插件只沿已批准方向读取接口：天气读取着色器库资源并驱动其天气集，水体读取该集和 TEImpactFX 的水面 PM，第一人称投影复用着色器库，PiP 读取第一人称投影函数、参数集及着色器库黑色占位纹理。引擎原生模块和已声明的引擎资源在所属插件审计中单列。业务 MI 可以在主工程引用插件，插件不得反向引用业务贴图。主工程 Legacy 目录外的包递归到 `/Game/Legacy/` 的引用须为 0，临时验证同样禁用 Legacy 资产。

**四段式命名。** 新交付业务资产使用 `<Prefix>_<AssetName>_<PartOrVariant>_<Descriptor>`，段间一个下划线，英文词组用 PascalCase，编号、型号和标准后缀按其原形书写。

| 字段 | 写法 |
|---|---|
| Prefix | `SM_` 静态网格、`SK_` 骨骼网格、`M_` 母材质、`MI_` 材质实例、`MF_` 函数、`T_` 贴图、`SSP_` 次表面配置、`MPC_` 材质参数集。前缀末尾的下划线即第一处分隔符。 |
| AssetName | 使用完整英文主体名或正式型号，如 Adobe、AK47、Humvee。禁止用 Wpn、Env 等混排缩写代替主体名。 |
| PartOrVariant | 部件或变体，如 Wall、Receiver、Barrel、Default，也可为两位变体号，如 01。 |
| Descriptor | 网格与实例用两位序号 01、02；贴图用 BC、ORM、N、DetailNormal、DirtMask、FeatureMask、Emissive、Mask。 |

合规示例：`SM_Adobe_Wall_02`、`SK_AK47_Base_01`、`MI_AK47_Receiver_01`、`T_AK47_Receiver_BC`。纹理可用数字部件，如 `T_FortStoneWall_01_BC`；共享库允许将 `Pack_01` 作为带编号部件，如 `T_Noise_Pack_01_Mask`。已发布的母材质、预设、MPC 和占位资产使用实际包名。系统资产按类型使用 DA（原生数据资产）、PM（物理材质）、NS（Niagara 系统）、L（关卡）等前缀；外部 DCC 工具校验的前缀范围见第 2 节表。

## 3. 表面方案、UV 与全品类纹素密度

**Layered。** 需要可复用平铺表面、建筑模块顶点混合和大尺度脏迹时选 Env。UV0 提供平铺表面与噪波坐标，顶点色为可路由的混合权重，UV1 为已绘制的跨块 DirtMask 连续坐标。UDIM 编号为 `1001 + U + 10 × V`，访问页前须保留整数部分。四个顶点表面和四个脏迹通道在材质属性上混合，最终输出单 Slab。

**户外地形。** Landscape 按世界 XY 平铺，使用六个原生权重绘制层。每个目标层使用独立的 BC、ORM、切线法线与物理材质。近景每米平铺一次时，1024 px 贴图对应水平地表 10.24 px/cm。远景通过增大平铺周期减少重复感。

**Pure Unique。** Prop、Weapon、Cloth、Skin 使用按部件烘焙的普通 2D 贴图与单象限 UV0；基础图通常保持平铺倍率 1，微法线可独立平铺。Glass、Foliage 使用普通 UV0；Decal 使用投影 UV 和图集子矩形。单表面母材质的业务参数与分组禁止使用 `Layer` 命名。Vehicle 使用独立烘焙外表面，可选普通贴图或按块导入的 VT；允许的高档漆层剥落由母材质内部实现。植被严禁 UDIM。不得把 Env 的分层槽或 UDIM 采样器带入普通 Unique 实例。

| 提交对象 | 已批准的目标纹素密度 | 取样部位 |
|---|---|---|
| Env 场景环境、建筑模块 | 1024 px/m（10.24 px/cm） | 模块主表面按最终平铺倍率测量 |
| Prop 通用道具 | 1024 px/m（10.24 px/cm） | 主要可见 UV 岛 |
| 静态载具 | 1024–1500 px/m | 主要车体面板 |
| 可驾驶载具 | 20–50 px/cm | 驾驶及近景可见部件，UDIM 按单块测量 |
| 1P 战术武器主体 | 100 ± 15 px/cm | 主体部件单独测量 |
| 1P 瞄具、机瞄 ADS 特写 | 130 ± 15 px/cm | 进入瞄准画面的近景部件 |
| 角色服装 | 10.24–20.48 px/cm | 按角色体量分级 |
| 1P 手臂皮肤与战术手套特写 | 40–60 px/cm | 前臂、手背及镜头内手套 |
| 其余角色、贴花、植被 | 以具体资产任务书为准 | 记录任务书目标；贴花按投影尺寸，植被按可见叶片测量 |
| 其余玻璃或 HUD | 按所属建筑、载具或 ADS 部件规格；独立屏幕依任务书 | 玻璃表面密度和投影图案的屏幕可读性分别检查 |

用 DCC 的最终模型尺寸和 UV 展开测量。方形贴图的一段 UV 边，`密度(px/cm) = 单块分辨率(px) × UV 边长 × 有效平铺倍率 ÷ 模型对应边长(cm)`。非方图分 U/V 方向换算。例：2048 px 贴图上横跨 0.5 UV 的边覆盖模型 100 cm、倍率 1，得到 10.24 px/cm。图集以实际子矩形内的像素计算，不能把整张图集的分辨率算给单个图案。Blender 与 UE 实测采用三角面积加权。对方形图，密度等于贴图边长乘以 |Base_UV_Tiling × UV_Scale|，再乘以 √(Σ UV0 三角面积 / Σ 世界三角面积 cm²)，缺省倍率取 1。UE 按 LOD0 / 材质槽读数，建筑平铺模块目标 10.24 px/cm，允许 8–16 px/cm。武器按主体与 ADS 两个镜头等级分别验收。

## 4. 源图位深、贴图后缀与 UE 导入

自产 SP 图采用每通道 16-bit TIFF 导出，尤其推荐自产法线保留 16-bit 精度。外部扫描或共享素材接受每通道至少 8-bit，8-bit 与 16-bit TIFF 均合规。UE Rule 09 对已记录且文件存在的来源读取 TIFF 格式和实际位深；历史资产缺本地源路径时记录其可追溯性。桌面工具还能读取其他常见源图格式，提交到 UE 的生产源图遵循 TIFF 要求。核对文件实际位深、通道内容和法线方向，再从同一套源图导入 UE。源图位深与运行时块压缩分开验收。下表适用 PC 目标，最终查看 UE 纹理编辑器中的压缩设置、像素格式、sRGB 与 VT 标记，并使材质节点的采样类型匹配。

| 后缀 | 编码与用途 | UE 导入与运行时检查 |
|---|---|---|
| `_BC` | 底色 RGB | sRGB 开，Color/Default；无 Alpha 的常规颜色可用 BC1，颜色精度要求高时用 BC7。 |
| `_ORM` | 通常 R=AO、G=感知粗糙度、B=金属度；Glass 的 R 为脏污覆盖、B 保留；Decal 的 R 为边缘磨损 | sRGB 关，线性打包。随母材质采用 Linear Color 或匹配的 Masks，检查各通道串色；RGB 常规 BC1，精度不足选 BC7。 |
| `_N` | 基础切线空间法线，UE 使用 DirectX 方向 | sRGB 关，Normalmap / BC5，Normal 采样。OpenGL 源在制作端转换一次 G，UE 中 Flip Green Channel 关闭。 |
| `_DetailNormal` | 可重复的编织、毛孔、金属微法线 | sRGB 关，Normalmap / BC5；在独立倍率下检查接缝、切线方向与远处 mip。 |
| `_DirtMask` | 环境脏迹分通道绘制，按实际使用保留 Alpha | sRGB 关，线性数据；RGB 可用 BC1，需要四通道或细渐变可用 BC7。Env 的 `DirtMask_VT` 匹配 Virtual Linear Color，DirtMask 关闭 Never Stream。 |
| `_FeatureMask` | 载具 R=剥落、G=熏焦、B=积泥、A 预留；HUD 在 R 写入分划或图案 | sRGB 关，Masks；业务 HUD 用 BC1/BC7，禁用 Never Stream。普通/虚拟遮罩分别匹配母材质槽位。 |
| `_Emissive` | RGB 发光颜色或线性权重；最终在线性空间乘强度 | Prop、Weapon、Decal 的 Color 槽用 sRGB 颜色图；Cloth、Vehicle 的 Masks 槽用线性 RGB、sRGB 关，Vehicle VT 版用 Virtual Masks。LDR RGB 可用 BC1/BC7，由实例参数调节 HDR 输出强度。 |
| `_Mask` | 通用单通道灰度或共享噪波 | 线性数据、sRGB 关，按实际槽核对单通道采样。 |

业务网格、实例和源纹理须能按相同资产主体与部件定位。项目禁用 POM 高度图，`_H` 从提交集移除；清理 UE 历史包前须查明引用。检查打包通道的单通道预览、贴图 mip 和实际实例采样。白色底色、中性法线、黑色特性遮罩等占位图仅用于可预期的默认外观。

## 5. 生产母材质白名单、插件归属与分档预算

清单内的表面母材质以原生 Substrate 着色节点输出至 Front Material，禁用传统 Material Attributes 兼容壳。常规路径使用直接 Slab。Cloth、Skin、Weapon 的前置 QualitySwitch 选择编译期分支；Vehicle 的前置 StaticSwitch 保留漆层质量路径。这四项是已批准的架构。Decal 在单 Slab 后接原生 Substrate Convert To Decal，并由 Coverage 控制投影覆盖。业务美术在 `/Game/` 的 MI 内调节暴露参数。

生产基线锁定 **1 个活动表面闭包、8–20 B/px**；六个扩展父级在 Low、Medium、High、Epic 全部走单闭包。表中读数依次为活动闭包数 / Substrate 每像素字节数。1P 三项按标准发布 MI 读取，其余用表中指定的默认或开关配置。既有 Vehicle 高档剥落保留单独批准的 2 / 44 预算。水面走原生 Single Layer Water BSDF → Front Material，编译器按一个闭包统计。后处理、GPU 水波和 PiP 捕获的整帧成本另测。

下表资产名与 Content Browser 一致。TEShaderLibrary 的母材质根为 `/TEShaderLibrary/PBR/Masters`，其余三组的根分别为 `/TEWaterSystem/Materials`、`/TEFirstPersonView/Materials`、`/TEDualRenderOptics/Materials`。

| 归属 / 生产父材质 | Low / Medium | High / Epic | 功能及交付时的判定 |
|---|---|---|---|
| TEShaderLibrary · `M_Master_Substrate_Env` | 1 / 8 | 1 / 8 | 底层与 4 个顶点表面、破碎噪波、细节磨损、UV1 脏迹、世界宏观变化及雨湿。检查通道路由、拼缝和高档积水反射。 |
| TEShaderLibrary · `M_Master_Substrate_Prop` | 1 / 8 | 1 / 8 | Unique 底色、ORM、法线；按需静态启用雨湿与上向落灰、发光。检查金属与非金属的干湿响应。 |
| TEShaderLibrary · `M_Master_Substrate_Weapon` | 1 / 8 | 1 / 8（各向异性开为 1 / 20） | 按大部件分槽；低两档裁剪微法线与各向异性，高两档按需启用；发光可跨档。拉丝跨岛时检查 UV 切线。封版高档仍只用一个活动 Slab。 |
| TEShaderLibrary · `M_Master_Substrate_Vehicle` | 1 / 8 | 2 / 44（默认剥落开） | 普通/UDIM VT、剥落、积泥与熏焦、微法线、发光。低两档单面内混合，高两档用原生 Vertical Layer 表现面漆与底漆。关闭剥落时四档均为 1 Slab。 |
| TEShaderLibrary · `M_Master_Substrate_Cloth` | 1 / 8 | 1 / 16（关 Fuzz 为 1 / 8） | 织纹微法线、原生 Fuzz、潮湿与发光。Low/Medium 裁剪 Fuzz；高两档检查棉、尼龙在掠射角的纤维响应。 |
| TEShaderLibrary · `M_Master_Substrate_Skin` | 1 / 8 | 1 / 20（默认） | Burley/AFIS 皮肤剖面、毛孔、皮脂双高光、雨汗。低两档裁剪 SSS 及毛孔；高两档无剖面且关闭毛孔为 8 B/px，仅毛孔为 16 B/px。按角色或 1P 手臂预设验收。 |
| TEShaderLibrary · `M_Master_Substrate_Glass` | 1 / 16 | 1 / 16 | 双面 Simple Volume，染色透射、IOR 折射、表面镀膜、脏污与内嵌发光。四档单 Slab，WPO 断开。 |
| TEShaderLibrary · `M_Master_Substrate_Decal` | 1 / 8 | 1 / 8 | Deferred Decal / Translucent，单 Slab → Convert To Decal → Front Material。颜色、法线、粗糙度进入 DBuffer；接收面开启 Receives Decals。图集裁剪、磨损、覆盖、可选发光，WPO 断开。 |
| TEShaderLibrary · `M_Master_Substrate_Foliage` | 1 / 16 | 1 / 16 | Masked、Two Sided，Two-Sided Wrap 的 SSS MFP 控制叶片透光，Opacity_Mask.R 控制轮廓；风摆可启用轻量 WPO，雨湿复用公共函数。Low 裁剪高频颤动。 |
| TEShaderLibrary · `M_Master_Substrate_Landscape` | 1 / 8 | 1 / 8 | 六层 LB_WeightBlend，距离双尺度采样、世界宏观色差及雨湿。单 Slab 直连 Front Material，WPO 断开。物理输出按同名六层权重分派。 |
| TEWaterSystem · `M_Master_SubstrateWater_01` | 1 / 8 | 1 / 8 | 原生水面 BSDF；按湖、河、雨洼预设检查水深吸收、焦散、泡沫及涟漪法线。 |
| TEFirstPersonView · `M_Master_SubstrateWeapon1P_01` | 1 / 8 | 1 / 20 | 标准武器 1P 预设，高两档各向异性；WPO 接显示投影。 |
| TEFirstPersonView · `M_Master_SubstrateSkin1P_01` | 1 / 8 | 1 / 20 | 手臂皮肤预设保留 SSS 与皮脂高光；共用 1P 投影。 |
| TEFirstPersonView · `M_Master_SubstrateCloth1P_01` | 1 / 8 | 1 / 16 | 袖口、手套织物预设高两档启用 Fuzz；共用 1P 投影。 |
| TEDualRenderOptics · `M_Master_SubstrateOpticsLens_01` | 1 / 8 | 1 / 8 | 单 Slab 直连 Front Material，兼容常规及 1P 投影。TruePiP 和单通道回退均须验收。 |

**发布许可与生产 Rule 03。** 生产 Rule 03 已完整收录上表全部 15 份母材质。TEShaderLibrary 提供 10 份，TEWaterSystem 提供水面 1 份，TEFirstPersonView 提供武器、皮肤和服装 3 份，TEDualRenderOptics 提供镜片 1 份。Slate 与 CLI 共用同一组精确资产路径。材质实例沿父链验证最终母材质，静态网格各材质槽使用同一白名单；路径不同的同名母材质会触发 Rule 03。各插件的渲染及性能专项仍按对应章节验收。

**三项制作接口。** 贴花业务实例继承 `/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Decal`，可从 `MI_Preset_PBR_Decal_Standard` 派生。用 `Decal_Opacity_Mask.R`、ORM.R 磨损、边缘指数与整体强度驱动 Coverage。图集使用 Decal Color 的 RG 指定矩形起点、BA 指定宽高，检查边缘 mip 扩边。

植被在 DCC 导出前写入**顶点色 R**：根部和连接处 0，叶尖或树梢 1，中间连续过渡，每个交付 LOD 都应保留。未绘制权重的网格禁止启用风场。`MPC_Weather.Global_WindStrength` 为全局标量，默认 1.0，0 时风位移归零。`Wind_Intensity` 为实例幅度，`Wind_Frequency` 为主摆频率；位移系数为 `Global_WindStrength × Wind_Intensity × saturate(VertexColor.R)`。用相同机位分别测试无风、有风、逆光透射和雨湿。

玻璃 HUD 使用 `MI_Preset_PBR_Glass_ParallaxHUD`。默认 `Projection_Mask` 为 `/TEShaderLibrary/_Core/Textures/T_Default_Black`；启用投影后，R 通道与 InBounds_Mask 相乘，驱动图案发光及局部透射衰减。按切线空间视线做偏移，Z 分母下限为 0.15，绕 UV 中心缩放；检查正视、斜视、亮背景和 [0,1] 外的图案截断。关闭静态开关时裁剪投影分支。

## 6. 参数面板与静态开关

按同级功能组编号。组内 `Sort Priority` 采用 **0–9 开关/通道路由 → 10–19 核心贴图 → 20–29 UV 平铺与已定义的坐标标量 → 30–49 物理及外观微调**。每组独立排序。功能关闭后隐藏或静态裁剪从属项。Glass 保留封版的 `IOR` 优先级 21，投影组为 2 开关、10 遮罩、20 比例、21 深度、30 色、31 亮度。

| 品类 | 面板分组（共用开关组为 00_Global_Switches） |
|---|---|
| Env | 01_Base_Layer，02_Vertex_Layer_01 至 04，03_Global_Breakup_Noise，04_DirtMask_Main 与 04_DirtMask_Layer_01 至 04，05_World_Macro_Variation |
| Prop / Weapon | 均有 01_Base_Surface；分别使用 02_Weather_And_Emissive、02_Surface_Details_And_Emissive |
| Vehicle | 01_Base_Armor，02_Armor_Peeling_And_Details，03_Mud_Scorch_And_Emissive |
| Cloth / Skin | Cloth 使用 01_Base_Surface、02_Cloth_Fuzz_And_Weave、03_Moisture_And_Emissive；Skin 使用 01_Base_Skin、02_SSS_And_Pore_Details |
| Glass | 01_Base_Glass，02_Parallax_Projection，03_Surface_Coating |
| Decal / Foliage | Decal 使用 01_Decal_Surface、02_Decal_Emissive；Foliage 使用 01_Foliage_Surface、02_Wind_And_Weather |
| Landscape | 01_Layer_01_Dirt 至 06_Layer_06_GrassBase，07_Distance_AntiTiling，08_Macro_And_Weather |

禁止添加 `Scale_U`、`Scale_V`、`Offset_U`、`Offset_V`、`Saturation`、`MetallicMult`、`RoughMax`、`RoughMin`。UV 使用标量等比平铺，粗糙度使用 `Roughness_Mult` 或已有品类前缀的同义参数，如 `Base_Roughness_Mult`。单表面参数禁用 Layer 命名。贴花投影器的图集矩形通过组件传入。

## 7. Lookdev、色卡、编译与交付证据

在 `/TEShaderLibrary/Lookdev/Maps/L_Lookdev_Master` 使用 **EV100 = 0.0** 固定曝光、相同相机和照明拍摄对照。以灰卡核对曝光，按品类观察掠射、逆光、遮罩边缘或风摆轮廓。用 Shader Complexity 看过绘，用 Substrate 可视化和编译统计核对活动闭包与字节。测试前后核对原有关卡、子关卡 SHA-256 及 Actor 变换；移除试验对象和临时资产，还原天气值、曝光与材质槽。

### 固定色卡与 Rule 26 像素验收

`/TEShaderLibrary/Lookdev/Meshes/SM_Lookdev_ColorChecker_01` 位于主关卡边缘。固定 EV100、光源、白平衡和相机，让展品与标尺同屏。先用 Macbeth ColorChecker Classic 的 24 个 D65/sRGB 色块核对中性灰阶、色偏和明暗，再比较材质参考块。炭黑橡胶 40、军绿漆 95、沙色漆 145、混凝土 130、参考白 235，均为 sRGB 等效亮度码值；军绿与沙色保留色相。铬和枪钢块使用金属响应，供掠射角反射与粗糙度对照。235 是实体参考白的码值，像素巡检的非金属上界为 243。测量使用源贴图；视口截图用于比较照明、反射和白平衡。

| Rule 26 判项 | 采样及分母 | 判级 |
|---|---|---|
| 死黑 | 业务 `_BC` 的源 mip 0，跳过 `_Core` 占位及默认贴图。排除全透明像素，部分透明像素各计一次。将 sRGB 解码到线性，用 `Y = 0.2126R + 0.7152G + 0.0722B` 计算亮度。低于 sRGB 码值 30 对应线性亮度的数量，除以全部可见像素数，含金属。 | 每项单独判级。占比 ≤ 5% 为 PASS，> 5% 且 ≤ 15% 为 WARN，> 15% 为 FAIL。 |
| 非金属过曝 | 同目录、同主体的 `_ORM.B` 按线性数据读取，以像素中心按归一化 UV 对齐，分块纹理按同块配对。8-bit B ≤ 128、16-bit B ≤ 32768 或浮点 B ≤ 0.5 为非金属。亮度高于 sRGB 码值 243 的可见非金属像素数，除以可见非金属像素数。 | 金属仅豁免过曝检查。无配对 ORM 时全部可见像素按非金属计；配对图存在但读不全时记录未测量并追查源图。 |

非金属安全区间为 **sRGB 等效亮度 30–243（含边界）**。实现使用两端精确 sRGB 解码值；0.015 和 0.90 是线性近似。全透明时记录无可见样本；全金属时记录过曝豁免并保留死黑读数。源图与 UE 对账使用原始计数及分母，避免百分比显示舍入影响分级。示例：共享库 `T_FortStoneWall_01_BC` 的封版源图记录为死黑 111 / 16,777,216（0.000662%）、非金属过曝 0 / 16,777,216，均通过。

### 编译与封版证据

执行 `Y:\Tools\TechnicalArt\VerifyEnvShader.ps1`，传入 `-Suite Library`，按验收机安装位置指定 UE 编辑器与本地 TELookTools 审计插件。四档映射为 Low=0、Medium=2、High=1、Epic=3。遍历 Glass 16、Decal 4、Foliage 8、Landscape 2 种开关组合，分别检查函数输出和所有材质输出可达性，命名重路由的隐式连接也须计入。

**v1.0 封版读数。** 80 个插件内容包，1,980 个可达表达式，着色器编译错误和警告均为 0；外部出站内容依赖、内容蓝图、重定向器、死节点均为 0。14 个 Legacy 外业务包递归引用 Legacy 为 0。Lookdev 主关卡和三个照明子关卡校验一致，19 个原有 Actor 变换一致。封版审计与 Lookdev 校验文件见第 10 节。

**2026-12-07 地形扩展验收。** 当前插件含 108 个内容资产。D3D12/SM6 每档编译 57 份材质、实例与函数，图表中 2,148 个表达式全部可达。六层同时绘制的实际组件在四档均为 1 Slab / 8 B/px，六种碰撞材质逐层回读一致。原有 97 个内容文件的 SHA-256 全部相同。审计记录见第 10 节。

## 8. 九个插件的职责与接入接口

| 负责插件 | 由谁提供数据、由谁使用 | 交付时看什么 |
|---|---|---|
| `TEShaderLibrary` | 提供 PBR 母材质、函数、标准 MI 和 `_Core` 公共资源，维护 Lookdev 与 Showcase。业务实例从对应预设派生。 | 在 `L_Lookdev_Master` 做固定曝光校准。宣传渲染使用 `L_Showcase_Studio`，三套灯光互斥；固定机位自转序列驱动 `Turntable_Pivot`，展品可挂在 `Showcase_Anchor` 下。 |
| `TETechnicalArt` | Editor 模块；Slate 面板和 `RunAssetAudit.ps1` 共用规则引擎。默认全库扫描范围为 `/Game`、`/TEShaderLibrary`、`/TEWeatherSystem`，排除 Legacy 与测试地图 `/Game/Maps/TestMaps`。显式“包含 Legacy”仅供调试。 | 在 Tools → TitanExclusion → 资产规范巡检器扫描，也可从内容浏览器右键送检。按 FAIL/WARN 和分类查看结果，双击定位资产。人工提示 INFO 默认隐藏。批量修复限工具标为可安全修正的属性，修复后重扫。 |
| `TEWeatherSystem` | `ATEWeatherController` 读取 `UTEWeatherPresetDataAsset`。`TransitionToWeather(Preset, Duration)` 从当前状态混合，时长单位为秒；`TimeOfDay` 按 0–24 小时设置。关卡提供可移动方向光、天光、天空大气、体积云、高度雾和无界后处理体积。 | 比较晴朗、阴天、小雨、暴雨、沙尘五种预设的湿润、阵风、能见度及雨尘粒子。屋顶须阻挡探测通道；进屋后局部雨尘与镜头效果淡出，全局湿度继续生效。 |
| `TEImpactFX` | `UTEImpactSubsystem` 根据阻挡命中的 `FHitResult.PhysMaterial` 查询 `DA_Impact_Config_01`。`SpawnImpactAtHit(Hit, Scale)` 和 `SpawnFootstepAtHit(Hit)` 分别读取 `FTEImpactSurfaceRule` 的 Impact、Footstep 配置。 | 检查实际碰撞返回的 PM、配置键和回退。贴花组件使用固定环形池，默认容量 128；超过容量时复用组件。美术配置尺寸、生命周期和末段淡出；空材质或空 Niagara 槽按配置继承默认值或静默。 |
| `TEWaterSystem` | `ATEWaterBodyActor` 持有边界、水深、流速和水面材质。`GetWaterSurfaceHeightAndNormalAt` 返回几何水面，`IsPointInWater` 检查边界及底面。`UTEWaterInteractionSubsystem.AddWaterRipple` 向随视口滚动的双 512 × 512 RG16F 高度场写入扰动。 | 同机位检视浅滩吸收、焦散、岸边白沫和多点涟漪。`UTEWaterCameraComponent` 处理水线、水下过渡并广播 `OnCameraSubmergedChanged`；`UTEWaterBuoyancyComponent` 的多点浮力须在开启物理模拟的组件上验证。 |
| `TEFirstPersonView` | `UTEFirstPersonViewSubsystem` 从主透视视图更新 `MPC_FirstPerson_View_01`；`UTEFirstPersonViewComponent.SetADSTransitionAlpha(Alpha, InterpSpeed)` 驱动独立 FOV。1P 材质在 WPO 使用 `MF_FirstPerson_Projection_01`，动态换装后调用 `PrepareViewMesh`。 | 封版默认腰射 55°、ADS 38°、深度倍率 0.18。用 105° 主相机、距参照墙 15 cm 的场景对照轮廓和墙面深度。视模补偿仅作用于显示网格；碰撞和第三人称模型沿用世界坐标。每世界一个投影 MPC，分屏或双目需另行验证。 |
| `TEProceduralAnimation` | `UTEWeaponProceduralComponent` 用二阶弹簧生成呼吸、步态、转向滞后、侧倾及回弹。`BindViewRig` 绑定动画根与相机，`TriggerRecoilImpulse`、`NotifyJumpOrLand` 提供显示事件，`SetADSState` 与 `GetADSAlpha` 提供共享开镜权重。 | 默认眼点为 `Socket_OpticAim`。换装可用 `SetOpticSocketTransform` 传入相对武器根的变换；眼点局部 +X 沿光轴、+Z 向上。`FinalProceduralTransform` 只应用一次。以相同输入时序和随机种子回放 60–240 FPS，满 ADS 时测两种插槽高度的光轴横向误差 < 0.01 cm。 |
| `TEFirstPersonBody` | `UTEFirstPersonBodyComponent.BindMeshes(Arms, Lower, Full)` 绑定三个独立骨骼网格。全身层提供主动画；双腿复制同名骨骼姿态，仅在本层隐藏 `spine_03` 子树，并按相机俯角和预设微退。 | 本地手臂、双腿均 `OnlyOwnerSee` 并关闭投影；全身本地 `OwnerNoSee`，启用动态影子时设 `bCastHiddenShadow`。以标准和重装配置在 −85° 验证双靴及近裁面，再查完整地面影子和远端全身。身份和影子覆盖接口为 `SetIsLocallyControlled`、`SetShadowCastingEnabled`。 |
| `TEDualRenderOptics` | `UTEScopeOpticComponent.BindLens` 绑定本地玩家、镜片槽和局部孔径半径，`SetOpticPreset` 设置倍率等光学参数，`SetADSAlpha` 接权重，`InjectEyeboxOffset` 接显示偏移，`SetRenderMode` 切换捕获方式。 | 镜片单独分槽，原点在圆心，+X 向前、+Y 向右、+Z 向上，UV0 覆盖全孔径。TruePiP 在 ADS 时使用独立窄视锥，默认 512 × 512、上限 60 Hz；腰射停 Tick 并释放捕获。SinglePassFallback 在镜内采样主画面，镜外保留原 FOV。 |

### 8.1 天气、水体与物理反馈的共享数据

天气预设 `DA_Weather_Clear_01`、`DA_Weather_Overcast_01`、`DA_Weather_LightRain_01`、`DA_Weather_Storm_01`、`DA_Weather_DustStorm_01` 位于 `/TEWeatherSystem/Presets`。预设湿度 `Global_Wetness` 写入着色器库 `MPC_Weather.Global_RainWetness`；含阵风的 `Global_WindStrength` 由植被和水面读取。`Global_DustAmount`、`LensRain`、`LensDust` 与 `CloudCoverage` 属于天气插件自有 `MPC_Weather_Effects_01`。业务落灰接收器把落灰量传给自身动态材质实例。

水面选用 `MI_Water_TacticalLake_01`、`MI_Water_RiverFlow_01` 或 `MI_Water_PuddleRain_01`。接入 `PM_Surface_Water_01`，开启项目网格距离场以验证靠岸泡沫。角色上的 `UTEMovementWaterBridgeComponent` 按胶囊浸没比例区分 Dry、ShallowWading、DeepWading 和 Swimming，游泳在 80% 进入、75% 退出。使用 `OnWaterDepthChanged`、`OnStowWeaponChanged` 和 `OnOxygenChanged` 驱动业务反馈。GPU 涟漪改变光学法线，浮力与角色水位使用几何水面查询。

七种碰撞表面按项目文件 `Y:\Config\DefaultEngine.ini` 注册。标准对象均位于 `/TEImpactFX/PhysicalMaterials`，默认映射为 `/TEImpactFX/Presets/DA_Impact_Config_01`。

| 引擎表面 | 标准物理材质 | 引擎表面 | 标准物理材质 |
|---|---|---|---|
| SurfaceType1 · Concrete | `PM_Surface_Concrete_01` | SurfaceType5 · Dirt | `PM_Surface_Dirt_01` |
| SurfaceType2 · Metal | `PM_Surface_Metal_01` | SurfaceType6 · Water | `PM_Surface_Water_01` |
| SurfaceType3 · Glass | `PM_Surface_Glass_01` | SurfaceType7 · Flesh | `PM_Surface_Flesh_01` |
| SurfaceType4 · Wood | `PM_Surface_Wood_01` | | |

在业务网格的材质槽、碰撞体覆盖或骨骼 Physics Asset 上选择实际生效的 PM。按业务使用的简单或复杂碰撞执行查询，开启 `bReturnPhysicalMaterial`。路由先查对象键，再查唯一匹配的非默认 SurfaceType，未匹配或同类型配置有歧义时使用默认规则。Landscape 保留着色器库内六个 `PM_Landscape_*` 对象；绘层后执行 **Build Landscape Physical Material**，在业务集成侧把实际命中对象映射到相应反馈，避免基础库反向依赖 TEImpactFX。

### 8.2 第一人称显示层的联调顺序

先在 `TEFirstPersonBody` 绑定全身、手臂与双腿，并给完整身体挂好投影所需的装备。再给本地武器、手臂及袖口分配第 5 节的 1P 预设，绑定相机与程序化根节点。通过 `SetOpticSocketName` 选择眼点或传入换装后的相对变换。将同一 ADS 权重送给视模投影和镜片，分别检查渲染深度、眼点对齐、镜内倍率与镜外视野。使用独立 FOV 的镜片在 `BindLens` 启用 `bFirstPersonProjection`。上身骨骼遮罩、显示投影、程序化变换和 PiP 捕获各由所属组件负责。

身体标准配置为 `DA_FPBody_TacticalDefault_01`、`DA_FPBody_HeavyArmor_01`。程序化配置为 `DA_ProcAnim_AssaultRifle_01`、`DA_ProcAnim_SMG_01`、`DA_ProcAnim_SniperRifle_01`。镜片预设为 `MI_OpticsLens_Holo1x_01`、`MI_OpticsLens_ACOG4x_01`、`MI_OpticsLens_Sniper8x_01`。`MF_Optics_PiPScope_01` 合成桶形畸变、边缘色散、动态出瞳黑边和中心分划；`MI_OpticsLens_ScreenFallback_01` 为单通道分支。基础玻璃的 HUD 投影仍按第 5 节的 R 通道遮罩验收。

### 8.3 专项验收入口

在对应关卡中固定相机、曝光和输入条件。运行 Session Frontend 的 Automation 前先停止 PIE，由用例创建测试会话。提交记录写明预设、档位、游戏视口分辨率及取证方式。

| 专项 | 关卡或配置入口 | 复测及证据 |
|---|---|---|
| 天气 | `/TEWeatherSystem/Maps/L_Weather_Showcase_01` | 用同一视点切换五种天气，检查户外与顶棚下的局部粒子、镜头中心、风和湿度；挂接新关卡后复核光、云、雾绑定。 |
| 物理反馈 | `/TEImpactFX/Presets/DA_Impact_Config_01` | 运行 `TitanExclusion.ImpactFX` 的七表面路由、环形复用与淡出、空槽与脚步用例；业务碰撞另附实际命中记录。 |
| 水体 | `/TEWaterSystem/Maps/L_Water_Showcase_01` | `TitanExclusion.Water.Showcase` 检查水上、半入水、水下，多点涟漪、涉水转游泳与浮力回读。 |
| 1P 投影 | `/TEFirstPersonView/Maps/L_FirstPersonView_Showcase_01` | `TitanExclusion.FirstPersonView` 核对母材质图和近墙深度。 |
| 1P 程序化 | `/TEProceduralAnimation/Maps/L_ProcAnim_Showcase_01` | `TitanExclusion.ProceduralAnimation` 核对跨帧率轨迹、连续视模冲量的恢复及换插槽后的误差。 |
| 1P 身体 | `/TEFirstPersonBody/Maps/L_FirstPersonBody_Showcase_01` | `TitanExclusion.FirstPersonBody` 核对所有者标志、低头双腿及动态地影。 |
| PiP | `/TEDualRenderOptics/Maps/L_DualRenderOptics_Showcase_01` | `TitanExclusion.DualRenderOptics` 核对捕获启停、倍率、回退和出瞳回中。同机位记录中央色标宽度及镜外采样；另附偏移前后对照图。 |

## 9. 外部 DCC、源图质检与 UE 提交流程

| 阶段 | 操作 | 交付证据 |
|---|---|---|
| 规则与安装 | `Y:\TitanExclusion-Tools\Shared\te_rules_schema.json` 保存命名、通道、密度及 Rule 26 配置，`Y:\TitanExclusion-Tools\Shared\te_rules.py` 提供共用校验。规则变更后运行 `Y:\TitanExclusion-Tools\Blender\build_blender_addon.ps1`，将 `Y:\TitanExclusion-Tools\Blender\te_blender_pipeline.zip` 拖入 Blender 4.2+ 安装。 | 记录工具规则版本。N 侧栏 **TitanExclusion TA** 可跟随界面语言或手动切换中英文。 |
| 网格与 FBX | 清洗名称，按实际尺寸、UV0、基础色分辨率和有效平铺倍率逐材质槽测量，按岛中心等比标定后复核 UV 边界和烘焙对位。植被按根部死区与过渡幂次烘焙 R，保留 G/B/A。完成命名、单位、旋转为零、缩放为一和导出目录检查后，以 −Z Forward、Y Up、Apply Transform、Smoothing = Face 导出。 | 提交 FBX、密度读数和植被 R 通道预览。八类工具目标（px/cm）为 Env 10.24、Prop 10.24、静态载具 12.5、可驾驶载具 35、1P 武器 100、ADS 瞄具 130、服装 15、1P 手臂/手套 50；验收区间见第 3 节。 |
| 源图 | 在带 Tcl/Tk 的 Python 3.10+ 环境双击 `Y:\TitanExclusion-Tools\TextureAuditorGUI\Launch_TextureAuditor.bat`。选目录及递归范围，检查命名、后缀、宽高分别为 2 的幂、通道位深、目录及 Rule 26。常见 PNG/TIF/TGA 可读像素；仅能读取文件头的格式须另提供可测源图。 | 导出 UTF-8 CSV，保留两个分母、越界像素数和百分比。历史 `_H` 可归档在源文件目录，交付集剔除。 |
| UE 导入与提交 | 以实际导入的 LOD0、MI 平铺倍率和纹理设置复测。Slate 与无头巡检共用 Rule 01–26，CLI 入口为 `Y:\Plugins\TitanExclusion\TETechnicalArt\Scripts\RunAssetAudit.ps1`。在适用品类的验证关卡运行专项用例，按 3.2 记录 Rule 27–30 的证据。 | 附 `Y:\Saved\Reports\AssetAudit\AuditReport.json` 或同目录的 Markdown 报告、Lookdev 对照图和适用的专项结果。源图 CSV 与 UE 读数有差异时，先核对源文件版本、Alpha、ORM 配对及瓦片。 |

## 10. 白皮书与验收记录索引

| 白皮书 | 对应业务 | 查阅内容 |
|---|---|---|
| [3.3 武器与硬表面资产制作规范（本地工作区）](TA_Standard_3.3_Weapon_HardSurface_Manual.md) | 第一人称视模、配件与硬表面道具 | 厘米标尺、建模与点法线、分区纹素密度、Designer 烘焙与 UE 提交 |
| 环境分层（`Y:\Docs\Technical_Art\TA_Spec_Env_Layered_Shader.md`） | Env | 顶点混合、UV1 DirtMask、天气与宏观变化 |
| 道具与武器（`Y:\Docs\Technical_Art\TA_Spec_Prop_Weapon_Shaders.md`） | Prop、Weapon | Unique、雨湿落灰、微法线及各向异性 |
| 载具（`Y:\Docs\Technical_Art\TA_Spec_Vehicle_Shader.md`） | Vehicle | 普通/VT、FeatureMask 通道、分档漆层剥落 |
| 织物（`Y:\Docs\Technical_Art\TA_Spec_Cloth_Shader.md`） | Cloth | Fuzz、织纹、潮湿、棉与尼龙预设 |
| 皮肤（`Y:\Docs\Technical_Art\TA_Spec_Skin_Shader.md`） | Skin | SSS 剖面、毛孔与皮脂、1P 手臂 |
| 光学玻璃（`Y:\Docs\Technical_Art\TA_Spec_Glass_Optics_Shader.md`） | Glass | 透射与折射、镀膜、HUD 视差公式 |
| 贴花与植被（`Y:\Docs\Technical_Art\TA_Spec_Decal_Foliage_Shaders.md`） | Decal、Foliage | Coverage、图集、双面透光、顶点风场与跨引擎映射 |
| 户外地形（`Y:\Docs\Technical_Art\TA_Spec_Landscape_Shader.md`） | Landscape | 六层权重、距离去重复、物理材质映射与权重纹理的工程配置 |

**验收记录。** 下列磁盘路径可随正文复制到 Confluence。UE 资产按挂载路径在内容浏览器查找，磁盘路径在工程工作区打开。

| 验收对象 | 本地记录 |
|---|---|
| 着色器库、Lookdev、地形 | `Y:\Saved\Reports\TEShaderLibrary\Library\Audit.json`、`Y:\Saved\Reports\TEShaderLibrary\Library\Lookdev.json`、`Y:\Saved\Reports\TEShaderLibrary\Landscape\LandscapeAudit.json` |
| 物理色卡、源图逐像素读数 | `Y:\Saved\Reports\TEShaderLibrary\ColorCalibration\Calibration_Acceptance.json`、`Y:\Saved\Reports\AssetAudit\TextureAudit_Rule26.csv` |
| 天气、碰撞反馈、水体 | `Y:\Saved\Reports\TEWeatherSystem\Acceptance.json`、`Y:\Saved\Reports\TEImpactFX\Acceptance.json`、`Y:\Saved\Reports\TEWaterSystem\Acceptance.json` |
| 1P 投影、动画、身体 | `Y:\Saved\Reports\TEFirstPersonView\Acceptance.json`、`Y:\Saved\Reports\TEProceduralAnimation\Acceptance.json`、`Y:\Saved\Reports\TEFirstPersonBody\Acceptance.json` |
| 生产 Rule 03 与 PiP 专项 | `Y:\Saved\Reports\TETechnicalArt\ProductionRule03\20261207-230900\Acceptance.json`（15 份母材质、同名反例及 SHA-256）；`Y:\Saved\Reports\TEDualRenderOptics\Acceptance.json`（PiP 渲染） |

2026-12-07 最近一次生产巡检检查 140 个资产，其中业务与天气 32 个、着色器库 108 个，0 FAIL、7 WARN。新增插件用各自包审计与自动化测试补足覆盖；PiP 封版对先前八个插件共 481 个文件的 SHA-256 校验一致。
