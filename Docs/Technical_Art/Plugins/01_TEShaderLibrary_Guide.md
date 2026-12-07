# 01 · TEShaderLibrary 着色器、Lookdev 与摄影棚

从一张业务 MI 开始。在内容浏览器开启 Show Plugin Content，找到 `/TEShaderLibrary/PBR/Presets`，在业务目录创建子实例，选取源图并保留继承关系。在固定机位核对表面响应后再进入宣传布光。

```text
BC / ORM / N / masks + UV + vertex color -> material instance -> Substrate -> Front Material
MPC_Weather ------------------------------^                         |
Lookdev lights + Macbeth chart ------------------------------------> reference image
Showcase anchor -> CineCamera / Sequencer -> MRQ_Showcase_4K ------> frames
```

## 十份母材质与实包预算

下表名称均以 `M_Master_Substrate_` 开头。数值为活动 Slab 数 / B·px⁻¹。Low 和 Medium 共用左列，High 和 Epic 共用右列。字节数是 Substrate 存储指标，整帧时间另测。

|后缀|Low / Medium|High / Epic|首先检查什么|
|---|---|---|---|
|Env|1/8|1/8|平铺组、顶点混合边界、UV1 污渍与跨模块拼缝|
|Prop|1/8|1/8|Unique ORM、粗糙度与上向积尘|
|Weapon|1/8|1/8；启用各向异性 1/20|拉丝切线、微法线、发光遮罩|
|Vehicle|1/8|默认剥落 2/44；关闭后单 Slab|车漆与底漆分界、VT 或常规纹理|
|Cloth|1/8|Fuzz 开 1/16，关 1/8|织纹尺度、掠射光绒毛|
|Skin|1/8|默认 1/20|SSS 剖面、皮脂高光与毛孔|
|Glass|1/16|1/16|透射、折射、HUD 图案边界|
|Decal|1/8|1/8|单 Slab 经 Convert To Decal 输出，Coverage 与接收面|
|Foliage|1/16|1/16|Masked 双面透光，根到梢的 R 权重及风摆 WPO|
|Landscape|1/8|1/8|六层权重、近远平铺与物理层输出，WPO 断开|

## 接口与美术参数

|类型或入口|职责与调节方法|
|---|---|
|`UMaterialInstanceConstant`、`UMaterialInstanceDynamic`|前者保存制作覆盖，后者接收运行时逐实例参数。先选正确父级，再调单个参数。|
|`UMaterialParameterCollection` / `MPC_Weather`|全局雨湿和风强按 World 生效。植被根部 R=0、叶尖 R=1；风强不负责修正整株全白的权重。|
|`FTEShaderLibraryEditorModule`|编辑器菜单的 `OpenStudio` 打开地图，`SelectSet` 切换互斥子关卡；通过 Tools 菜单操作。|
|`MF_Glass_ParallaxProjection`|局部视向的 XY 除以安全 Z，偏移中心缩放 UV。HUD 线性遮罩取 R，默认黑。先调 Pattern_Scale，再调深度与亮度。|

同级组内 0–9 放开关、10–19 放贴图、20–29 放标量 UV、30–49 放物理微调。Unique 使用单套表面命名。用 `Roughness_Mult`；提交前检查 `Scale_U/V`、`Offset_U/V`、`Saturation`、`MetallicMult`、`RoughMax/Min` 等禁词。对建筑密度先测网格 UV0，再乘实例平铺倍率。

## 在 Lookdev 校准到可重复的画面

打开 `/TEShaderLibrary/Lookdev/Maps/L_Lookdev_Master`，在同一视口固定 EV100=0、白平衡、机位和照明。让展品与 `SM_Lookdev_ColorChecker_01` 同屏。先观察 Macbeth 24 色中的中性阶，再查看橡胶 40、军绿 95、沙色 145、混凝土 130、白参考 235；铬和枪钢块用于比对金属反射。数值为 sRGB 等效亮度。保留参考帧后仅改变一个参数；跨机对比时记录色彩输出与观察档位。Rule 26 使用源像素和独立非金属分母，见巡检册。

## 4K 自转与环绕操作

1. 打开 Tools → TEShaderLibraryEditor → Open Showcase Studio。选择 TacticalDark、DesertDaylight 或 CleanStudio，确认仅一套灯光可见。
2. 在业务工作副本中，将展示物挂在 `Turntable_Pivot` 或其 `Showcase_Anchor` 子节点下。固定主视角自转选 `LS_Showcase_Plinth_Spin_360`；固定物体拍环绕选 `LS_Showcase_Turntable_360`；细节推轨选 `LS_Showcase_Macro_Pan`。
3. 双击序列，启用 Camera Cuts 观察构图。空格播放/暂停；自转序列为 30 fps、10 秒，播放输出第 0–299 帧，360° 闭合键在末端。在 MRQ 添加序列，指定 `L_Showcase_Studio` 和 `MRQ_Showcase_4K`，核对 3840×2160、输出目录和相机切换轨，先渲首中末三张。
4. 导出序列帧，按 30 fps 合成。物体原地而摄影机仍绕行时检查所选序列；物体跳帧时检查是否同时给父枢纽与子件加了旋转轨。材质槽发白时先看色卡与曝光，再查底色 sRGB、ORM 线性及金属区域。

[母材质完整参数与白皮书索引](../TA_Standard_3.1_Art_Production_Manual.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
