# 《泰坦禁区》插件架构与学习索引

UE 5.8 · Win64 · 2026-12-07。美术先从 01 的 Lookdev 建立观察基准，再用 02 核对导入质量。角色或装备开发从 10 的装配事件进入，按问题追到 06–09。测试入口、单位和相机归属见各册。

## 十个插件与代码依赖

箭头从使用方指向提供方。表中单列项目级插件依赖；Engine、Niagara 等引擎模块见各插件描述文件。C++ 依赖、资产引用与运行时委托需要分别检查。

|手册|插件负责什么|直接声明的项目插件|
|---|---|---|
|[01 着色器与摄影棚](01_TEShaderLibrary_Guide.md)|资产底色、表面响应、校准与出片|无|
|[02 编辑器巡检](02_TETechnicalArt_Guide.md)|按挂载路径和真实资产属性审核，生成可归档报告|无，Editor 模块|
|[03 天气](03_TEWeatherSystem_Guide.md)|天气混合、室外效果和全局参数的写入|TEShaderLibrary|
|[04 表面反馈](04_TEImpactFX_Guide.md)|碰撞结果映射到物理表面，复用贴花及粒子|无|
|[05 水体](05_TEWaterSystem_Guide.md)|水面、光学、波场、相机、浮力与角色状态|TEShaderLibrary、TEImpactFX|
|[06 视模投影](06_TEFirstPersonView_Guide.md)|独立 FOV、近墙显示深度与材质 WPO|TEShaderLibrary|
|[07 程序化动画](07_TEProceduralAnimation_Guide.md)|视模弹簧、动作姿态与眼点对齐|无|
|[08 本地身体](08_TEFirstPersonBody_Guide.md)|双腿、手臂与第三人称全身投影|无|
|[09 双渲染镜片](09_TEDualRenderOptics_Guide.md)|局部捕获、单通道回退与出瞳暗角|TEFirstPersonView、TEShaderLibrary|
|[10 模块化装配](10_TEWeaponModularity_Guide.md)|七槽配置、属性重算、眼点与镜片绑定|TEProceduralAnimation、TEDualRenderOptics|

## 联调 API 速查

|负责人|给对方的数据|核对方法|
|---|---|---|
|天气 → 表面|ATEWeatherController::TransitionToWeather；全局雨湿、风强|在固定时刻切预设，先读 MPC，再看反射与叶尖|
|碰撞 → 表现|UTEImpactSubsystem::SpawnImpactAtHit / SpawnFootstepAtHit|比较 Hit.PhysMaterial 与配置键|
|水体 → 角色|GetWaterSurfaceHeightAndNormalAt、OnWaterDepthChanged|在同一世界位置记录表面高度与胶囊状态|
|装配 → 动画 → 镜片|BindViewSystems、GetActiveOpticEyeRelativeTransform、GetADSAlpha、SetADSAlpha|改装台 1/2/3 换方案；动画验证关卡 Q 换眼点；光学关卡 F 换捕获模式|
|角色 → 身体 / 投影|BindMeshes、PrepareViewMesh、SetADSTransitionAlpha|身体关卡 V 对照影子；1P 投影关卡 P 对照墙边轮廓|
|提交 → 质检|FTitanAudit::Begin / Step / Export|对照扫描范围、资产数、严重等级与原始报告|

## 从输入到屏幕

```text
DCC mesh / source textures -> import -> business MI -> surface master -> scene color
                                      |                 ^
                                      v                 |
                                  editor audit     rain / wind MPC <- weather preset
collision + physical material -> impact pool            |
water surface query -> movement / buoyancy / camera     +-> water normals
local player -> world camera -------------------------------> view projection (WPO)
build preset -> assembly -> eye transform -> procedural pose -> display mesh
                       +-> lens + optic profile -> local PiP -> lens material
animation ADS alpha --------------------+-------> optics / optional FOV consumer
full-body pose -> lower-body pose and upper mask     full body -> ground shadow
```

装配只在配置变化时更新眼点、材质和数值。动画每帧更新显示姿态。业务角色把同一个 ADS 权重送给光学和视模投影；重复平滑会让镜片、姿态与 FOV 到达终点的时刻不同。第三人称身份与阴影由身体组件管理，不依靠镜片切换。

## 接入顺序与复测入口

|联调问题|先观察的量|复测地点或操作|
|---|---|---|
|纹理偏色，湿面反射过亮|源图可见样本、物理色卡灰阶、全局雨湿值|Lookdev 固定 EV100，再切 Weather 预设|
|相机入水，角色仍在行走|水面高度、胶囊浸没比例、移动模式|水体关卡沿坡行走，再观察相机独立过水线|
|换配置后眼点偏移|根组件空间的眼点、ADS 权重、镜片局部轴|改装台 1/2/3，随后在动画及光学关卡单测|
|第一人称看见第三只手或重影|Owner、三个网格的可见性与投影标志|身体关卡 1/2/3，V 切换阴影|
|巡检看起来全绿|扫描根、业务/只读统计、专项报告|检查 CLI 的 scope，再读插件注册表审计|

## 封版验收与交付边界

新插件含六个配件 DA、两个整套 DA、十个显示网格和一张地图。九个既有插件目录作为哈希基线。整合时仅在业务层消费组件、预设与委托。主工程 `/Game/Legacy` 和测试沙盒按生产扫描范围隔离；资产对 Legacy 的递归引用仍须从依赖图检查。美术资产遵循四段式，模块与引擎自带类型保留原名。

编译日志说明目标能否构建，PIE 截图说明指定机位的外观，注册表记录内容依赖，哈希记录封版文件身份。RTX 3060 12 GB 在 1080p 达到整帧 6.94 ms 的结论需要目标机测量。专项测试可从编辑器 Automation 搜索各册给出的测试前缀。手册目录由根 `.gitignore` 排除，3.1 的导航在同一工作区解析。

[3.1 美术生产手册](../TA_Standard_3.1_Art_Production_Manual.md) · [3.2 资产提交清单](../TA_Checklist_3.2_Asset_Submission.md)
