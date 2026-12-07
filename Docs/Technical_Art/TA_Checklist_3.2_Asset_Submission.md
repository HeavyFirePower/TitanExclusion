# 3.2 《泰坦禁区 (TitanExclusion)》美术资产提交前自查 Checklist

**v1.0 封版全量版 · 2026-12-07**  
适用于新增与迁移资产的 MR / Commit。共 30 条门禁。对适用项填写实测值或附报告、截图；品类无关项注明“不适用”及理由。参数、发布父材质与验收依据见 `Y:\Docs\Technical_Art\TA_Standard_3.1_Art_Production_Manual.md`。

**执行口径。** 封版 `TETechnicalArt` 提供 Rule 01–26 的适用检查，14、19、20、25 中的目视或目标机提示为 INFO，仍需美术签核。Rule 26 在 UE 和桌面源图工具均可测量。Rule 27–30 由插件专项测试、PIE 检查及提交证据验收，当前 Slate / CLI 不生成这四条结果。生产 Rule 03 已完整收录 3.1 第 5 节的全部 15 份母材质。

资产 / MI：________　提交人：________　画质 / 平台：________　任务书 / 报告 / 截图：________

## A. 目录、命名与引用

- [ ] **01. 目录归属。** 业务资产放在 `/Game/` 对应品类与对象目录，网格直接放对象根目录；实例进 `Materials/`、贴图进 `Textures/`。没有新建 `Meshes/` 子目录。
- [ ] **02. 四段命名。** 名称符合 `<Prefix>_<AssetName>_<PartOrVariant>_<Descriptor>`。核对 SM、SK、M、MI、MF、T、SSP、MPC 前缀，用 PascalCase 完整英文名或正式型号；部件允许英文词组或两位数字（如 `T_FortStoneWall_01_BC`），网格/实例末段两位编号。共享贴图允许编号部件如 `T_Noise_Pack_01_Mask`。系统资产核对所属插件的类型前缀。
- [ ] **03. 实例与占位。** 记录业务 MI → 发布预设 → 实际母材质的父链，在 3.1 第 5 节 15 个父级中核对。检查实例与静态网格材质槽的最终父级完整路径。生产 Rule 03 对着色器库 10 份、水面 1 份、1P 视模 3 份及光学镜片 1 份使用同一白名单。插件纹理占位来自 `/TEShaderLibrary/_Core/Textures/`，天气集和皮肤剖面来自插件 `_Core/`；业务覆盖保存在主工程实例。
- [ ] **04. 插件审计。** 用 Asset Registry 核对软、硬及管理依赖。TEShaderLibrary 外部出站内容依赖为 0；其余插件按手册第 2、8 节的准入方向确认违规外链为 0，所有插件内容蓝图、重定向器为 0。引擎原生类模块单列，提交封版插件变更时核对受保护文件的 SHA-256。
- [ ] **05. Legacy 隔离。** 已核对主工程 Legacy 目录外业务包递归到 `/Game/Legacy/` 的引用为 0，测试模型、纹理和临时实例同样通过检查。

## B. UV、纹素密度与贴图

- [ ] **06. 表面方案。** Env 的 UV0 平铺、顶点混合和 UV1 连续 UDIM 脏迹各自正确；普通 Unique 使用独立 UV0 烘焙图。Vehicle 仅在 VT 分支使用 UDIM，核对瓦片编号与采样器；Foliage 使用普通 2D 纹理，禁用 UDIM。
- [ ] **07. Env / Prop / Vehicle 密度。** 已按最终尺寸和 UV 测量。Env、Prop 为 1024 px/m（10.24 px/cm）；静态载具为 1024–1500 px/m，可驾驶载具为 20–50 px/cm。UE 端按 LOD0 / 材质槽统计三角面积，应用实例 `Base_UV_Tiling` 和 `UV_Scale`。建筑平铺模块的 Rule 07 容差为 8–16 px/cm，超出为 WARN；记录取样面、分辨率与实际倍率。
- [ ] **08. 武器与角色密度。** 1P 武器主体 100 ± 15 px/cm；瞄具 / ADS 特写 130 ± 15 px/cm；服装按体量 10.24–20.48 px/cm；1P 手臂及战术手套特写 40–60 px/cm。其余角色、贴花、植被按任务书核查，玻璃按所属部件或任务书核查。检查图集子矩形的有效像素。
- [ ] **09. 源图与后缀。** 自产 SP 按 16-bit TIFF 导出；共享扫描素材每通道至少 8-bit，8-bit 与 16-bit TIFF 均可提交。自产法线优先 16-bit。核实宽高各为 2 的幂、实际位深与法线方向。已记录且存在的源路径执行 UE Rule 09，历史源路径缺失另记。底色、ORM、基础法线、微法线、脏迹、特性遮罩和发光图分别使用 `_BC`、`_ORM`、`_N`、`_DetailNormal`、`_DirtMask`、`_FeatureMask`、`_Emissive`；通用单通道使用 `_Mask`。提交集已移除禁用的 `_H` 高度图。
- [ ] **10. 颜色与打包数据。** BC 使用 Color、sRGB 开；ORM、DirtMask、FeatureMask、通用数据 Mask 使用与目标槽匹配的线性采样、sRGB 关。DirtMask 与 HUD 遮罩关闭 Never Stream。在纹理编辑器逐通道检查，按精度和 Alpha 需求选用 BC1/BC7，核对运行时格式。
- [ ] **11. 法线与发光。** N、DetailNormal 使用 Normalmap / BC5、sRGB 关，源数据采用 DirectX 绿通道方向，UE Flip Green Channel 关闭。Emissive_Map 在 Prop/Weapon/Decal 的 Color 槽使用颜色编码，在 Cloth/Vehicle 的 Masks 槽使用线性数据；普通与 VT 类型匹配，实例中已核对发光亮度。

## C. 材质图与品类外观

- [ ] **12. 原生材质图。** Front Material 可追溯至本品类批准的原生 Substrate 路径，无 Material Attributes 兼容壳。地形六层先混合后进单 Slab，水面走原生 Single Layer Water BSDF，贴花接 Convert To Decal。函数输出、材质输出和命名重路由均已追踪，孤立死节点为 0。
- [ ] **13. 面板与裁剪。** 同级编号分组，Sort Priority 0–9 为开关/路由、10–19 核心贴图、20–29 UV 等标量、30–49 物理微调。已核对开关从属项与静态裁剪。无 Scale_U/V、Offset_U/V、Saturation、MetallicMult、RoughMax/Min；粗糙度沿用 Roughness_Mult 系列，单表面参数无 Layer 命名。
- [ ] **14. Env。** 在两块相邻建筑模块上观察顶点层、破碎噪波和 UV1 DirtMask 接缝；仅启用用到的层与通道。切换湿润及宏观变化后仍保持单 Slab。
- [ ] **15. Prop / Weapon。** 道具按需开启雨湿、落灰与发光。武器按主要部件分槽，ADS 镜头检查微法线和拉丝方向；Low/Medium 裁剪微法线与各向异性，High/Epic 启用各向异性仍为 1 Slab。
- [ ] **16. Vehicle。** FeatureMask 的 R/G/B 分别对应剥落、熏焦、积泥。已检查普通或 UDIM 预设、连续 UV 和平铺微法线。剥落开启时低两档 1 Slab / 8 B/px，高两档沿用封版 2 Slabs / 44 B/px；关闭后四档单 Slab。
- [ ] **17. Cloth。** 用掠射光检查织纹、Fuzz 和潮湿。低两档裁剪 Fuzz，高两档开启 Fuzz 为 1 Slab / 16 B/px；关闭时为 1 Slab / 8 B/px。
- [ ] **18. Skin。** 核对角色或 1P 手臂预设、插件内 SSP_Default_Skin、尺度及毛孔方向。高两档对照背光散射、皮脂与雨汗，低两档裁剪剖面和毛孔；活动 Slab 数均为 1。

## D. Lookdev 与提交前门禁

- [ ] **19. 统一观察条件。** 在 `L_Lookdev_Master` 固定 **EV100 = 0.0**、相机及照明，让 `SM_Lookdev_ColorChecker_01` 的 24 色 Macbeth 与材质参考块同屏，核对灰阶、白平衡、铬和枪钢，再拍摄功能开关的同机位对照。Glass 检查亮背景和斜视透射，Foliage 检查叶片双面透光与裁剪轮廓。
- [ ] **20. 实测与复原。** 验证后清除临时资产与 Actor，还原天气、曝光、材质槽。主关卡及三个照明子关卡 SHA-256、原有 Actor 变换与测试前一致。
- [ ] **21. 贴花实例继承。** Decal MI 继承 `/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Decal`。核对单 Slab → Convert To Decal → Front Material、DBuffer 接收面及零 WPO。覆盖率 0 应露出接收面；恢复为 1 后检查颜色、法线、粗糙度及图集裁剪。
- [ ] **22. 植被风摆顶点色。** 在静态网格编辑器逐 LOD 查看 Vertex Color Red，根部为 0、叶尖为 1，中间连续；未绘制权重时禁止启用风场。在风动画开启、实例 Wind_Intensity 和 Wind_Frequency 为 1 时将 `MPC_Weather.Global_WindStrength` 从 0 切至默认 1.0，检查根部固定和叶尖摆动，并核对 Low 裁剪高频颤动。
- [ ] **23. HUD 遮罩。** 在 `MI_Preset_PBR_Glass_ParallaxHUD` 的 Projection_Mask 使用线性 R 通道图案、Masks 采样、BC1/BC7、sRGB 关、Never Stream 关。黑色占位时无图案发光；赋图后检查视差、[0,1] 边界和局部透射衰减。
- [ ] **24. 分级开关。** 保留 Cloth、Skin、Weapon 的前置 QualitySwitch 和 Vehicle 的前置 StaticSwitch。业务人员仅在 `/Game/` 的 MI 调整暴露参数，核对目标画质与预设。
- [ ] **25. 缺陷与性能门禁。** Low、Medium、High、Epic 编译均为 0 错误、0 着色器警告。在 Shader Complexity / Substrate 视图与编译统计中核对过绘、活动闭包数及 3.1 第 5 节预算。地形、水体、三份 1P 与 PiP 四档均为一个活动闭包（8–20 B/px），Vehicle 高档剥落按第 16 条的豁免验收。首个 Vertical Slice 须记录 RTX 3060 12 GB、原生 1080p、144 FPS / 整帧 ≤ 6.94 ms 的真机结果；封版编译机 RTX 5070 Ti 数据单列。

## E. 物理色域与运行时插件专项门禁

- [ ] **26. PBR Albedo 像素范围。** 对业务 `_BC` 与同目录同名 `_ORM` 在源图 GUI 和 UE 复核。排除透明度为零的像素，按线性 Rec.709 亮度比较 sRGB 等效码值。死黑为 < 30，占全部可见像素；过曝为 > 243，只占可见非金属像素（8-bit ORM.B ≤ 128）。无 ORM 时全图按非金属，已配对但不可读时补图复测。两项各自 ≤ 5% PASS、> 5% WARN、> 15% FAIL。附原始计数、分母、百分比及对账结果，Lookdev 同屏色卡图供目视复核。
- [ ] **27. 碰撞物理材质与反馈路由。** 对适用的静态网格、骨骼碰撞体、水体及地形，用业务实际碰撞通道和复杂度查询，启用 `bReturnPhysicalMaterial`，记录命中 PM、SurfaceType 与反馈规则。标准 `PM_Surface_*_01` 七类为 Concrete、Metal、Glass、Wood、Dirt、Water、Flesh，键见 `DA_Impact_Config_01`。验证弹着与脚步各自走预期规则，空槽按默认或静默回退；地形绘层后构建物理材质并核对六层对象的业务映射。附查询记录或专项测试结果。
- [ ] **28. 1P 投影材质与眼点。** 本地显示网格按部件派生 `MI_Weapon1P_Standard_01`、`MI_Skin1P_Standard_01`、`MI_Cloth1P_Standard_01`，检查 WPO 接 `MF_FirstPerson_Projection_01`。用 105° 主相机、15 cm 参考墙复核投影开关下的近墙深度与轮廓。检查 `Socket_OpticAim` 相对动画根的坐标与方向，局部 +X 朝前、+Z 向上；同一 ADS 权重下切换高低插槽，满 ADS 时眼点到光轴的横向误差 < 0.01 cm。附深度对照和误差读数。
- [ ] **29. 本地双腿、远端全身与投影。** 检查 `BindMeshes(Arms, Lower, Full)` 顺序与骨骼兼容性。`Arms1PMesh`、`LowerBody1PMesh` 仅拥有者可见并关闭投影；双腿同步全身姿态且仅隐藏自身 `spine_03` 子树。`Body3PMesh` 在本地 `OwnerNoSee`，投影开启时启用 `bCastHiddenShadow`。用 −85° 低头、斜射地影、远端观察三张图确认双靴可见、胸肩未遮挡、地影含头部/背包/四肢且远端全身可见。
- [ ] **30. PiP 镜片与出瞳遮罩。** 镜片独立槽派生自 `M_Master_SubstrateOpticsLens_01`，UV0 覆盖孔径，圆心与网格原点一致。固定主相机，用 1×、4×、8× 预设比较镜内同一色标尺寸和镜外视野。注入 `InjectEyeboxOffset` 后黑边应随输入偏移并平滑回中，中心分划清晰。腰射捕获增量为零，`SinglePassFallback` 释放捕获并在镜内采样主画面，切回 TruePiP 可恢复。附同机位对照、两种模式的捕获状态与回中结果。
