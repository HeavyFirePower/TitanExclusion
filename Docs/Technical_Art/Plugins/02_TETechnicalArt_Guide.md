# 02 · TETechnicalArt 双语资产巡检

在编辑器顶部工具栏或 Tools → TitanExclusion 打开资产规范巡检器。也可在内容浏览器选择资产或文件夹，从右键菜单送入巡检器。默认扫描生产业务、天气和只读着色器库。界面按编辑器语言选择中英文。双击行定位资产，按状态和分类缩小范围；人工 INFO 默认收起。

```text
folder / selection -> FTitanAudit.Begin -> Asset Registry -> one Step per asset
                                      -> mesh / material / graph / source pixels
                                      -> FAuditRow -> Slate list / JSON / Markdown
                                                      |
                                             explicit safe property fix
```

## 26 条规则怎样触发

|规则|会读什么；遇到结果如何处理|
|---|---|
|01 目录|业务网格在对象根、MI 在 Materials、贴图在 Textures；移走违规 Meshes 子目录后修复引用。|
|02 命名|按类型匹配前缀、主体、变体及后缀，支持两位数字变体和贴图继承的编号部位。禁混排缩写和交付用 _H。|
|03 材质归属|追溯实例父链及网格材质槽，检查封版父级与业务实例。空槽需确认。生产 Rule 03 已完整收录全部 15 份母材质（着色器库 10、水面 1、1P 视模 3、光学镜片 1）。实例父链与网格槽共用精确对象路径校验。|
|04 插件完整性|检查只读库对外依赖、内容蓝图及残留重定向。跳到外部包确认依赖方向。|
|05 Legacy|递归检查硬软包依赖。即使 Legacy 本身排除，业务对 Legacy 的引用仍会被发现。|
|06 表面与 UV|各 LOD/section 检查 UV0；使用 Env 污渍的网格需额外 UV。植被检查不合规的 VT。|
|07 场景纹素密度|LOD0 Env / Prop 且 Base_BC 有效时，求 sqrt(像素三角面积和/世界三角面积和) × abs(Base_UV_Tiling) × abs(UV_Scale)。建筑允许 8–16 px/cm，Prop 对照 10.24；载具提示人工测量。|
|08 武器、角色密度|对相应静态网格段与骨骼网格提示人工复核；按 3.1 的武器、瞄具、服装或手臂目标回 DCC 测量，附分辨率。|
|09 源图|有可访问来源时检查 TIFF 与每通道至少 8 bit；源文件不可达跳过该来源。自产法线优先 16 bit。|
|10 底色、掩码|_BC 开 sRGB；_ORM、_DirtMask、_FeatureMask 关 sRGB；_DirtMask 允许流送。|
|11 法线、发光|法线及 DetailNormal 用 Normalmap、线性、关闭 Flip Green；发光源编码需复核。|
|12 原生图表|按品类核对 Front Material 的节点类型，并从输出反查函数和材质孤立节点；天气专用域有单独检查。|
|13 实例参数|检查排序范围、禁用参数和 Unique 的 Layer 命名；组内详细排序按 3.1 核对。|
|14 Env|INFO。目视拼缝、顶点混合与污渍过渡，附同机位图。|
|15 Prop / Weapon|业务实例产生专项复核提示；检查硬表面粗糙度、拉丝、微法线与发光。|
|16 Vehicle|检查 VT 配置、剥落覆盖和泥污分布，按项目保留专项 WARN。|
|17 Cloth|在正面与掠射光下比较织纹方向和 Fuzz，保留专项复核记录。|
|18 Skin|逆光查看薄区透光与皮脂高光，排查泛蜡外观。|
|19 Lookdev 相机|INFO。锁 EV100=0、色温与机位，保留色卡同屏证据。|
|20 Lookdev 复原|INFO。检查还原关卡、照明、临时资产和哈希。|
|21 贴花|父级、Deferred Decal 域及 Convert To Decal 覆盖输出须匹配。|
|22 植被|开风场时在材质段检查顶点 R 有根 0、尖 255；仅两端、缺中间值会提示检查过渡。|
|23 玻璃 HUD|开启视差投影时检查 Projection_Mask 存在、线性、允许流送；图案写入 R。|
|24 分级架构|复核 Cloth/Skin/Weapon 的 QualitySwitch 与 Vehicle 的 StaticSwitch。|
|25 性能|INFO。核对 Substrate 活动闭包与实机时间，保存目标硬件记录。|
|26 像素范围|取非占位 _BC 的源 mip0；死黑除以全部可见像素，非金属过曝除以可见非金属像素。各项 >5% WARN、>15% FAIL。|

Rule 26 排除 Alpha=0；BC 按线性 Rec.709 权重计算亮度，比较 sRGB 30、243 精确解码值。同块同名 ORM.B 的 8 bit 值 ≤128 属非金属，缺 ORM 时全部按非金属。读源失败需检查原始数据。界面的“通过/警告/违规”以每个资产最严重结果计数，规则行可以多于资产数。3.2 的 27–30 属专项提交门禁。

## API、命令与复测

|入口|用途|
|---|---|
|`STitanAssetAuditWindow`|交互扫描与筛选；安全修正行直接写回相应贴图属性。修正后重扫。|
|`FTitanAudit::Begin / Step / Export`|预备去重清单、逐资产求值、输出报告。扫描范围由 `InScope` 在核心限制。|
|`FTitanAudit::ApplyFix`|仅对声明了修正动作的行操作，如校正 sRGB 和流送；父材质、UV 与像素内容交回制作端。|
|`UTitanAssetAuditCommandlet`|与 Slate 共用引擎，用于批处理与提交门禁。|

在项目根使用 PowerShell。首条覆盖发行版默认范围，第二条演示限定扫描；默认结果写 `Saved/Reports/AssetAudit/AuditReport.json` 和同名 Markdown。

```powershell
& ./Plugins/TitanExclusion/TETechnicalArt/Scripts/RunAssetAudit.ps1
& ./Plugins/TitanExclusion/TETechnicalArt/Scripts/RunAssetAudit.ps1 -Paths @('/Game/Environment')
```

退出码 0 含“只有 WARN”，1 表示规则违规，2 表示执行或导出失败。图形界面点“扫描全库”不需进入 PIE。本版接受 `/Game`、`/TEShaderLibrary`、`/TEWeatherSystem` 三个根；独立新插件使用专项 Asset Registry 报告。默认全库排除 Legacy 分支与包名恰为 /Game/Maps/TestMaps 的测试地图；显式 IncludeLegacy 只供调试。若“全绿”与贴图观感不符，先核对 scope、分母、MI 父链和源图是否可读，再决定是否重导。

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
