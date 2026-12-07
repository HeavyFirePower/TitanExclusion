# 03 · TEWeatherSystem 天候混合与室内外预览

天气控制器把一个可编辑的数据快照转换成同一世界的照明、材质与相机局部特效。关卡中放置一套环境组件与一个天气控制器，能让关卡美术在固定机位复现变化。

```text
DA preset -> FTEWeatherState -> controller interpolation -> sun / sky / cloud / fog
time of day --------------------------^               +-> MPC rain + wind -> MI
camera -> roof trace -> OutdoorExposure --------------+-> lens + local Niagara
                                                       +-> effects MPC -> dust receiver
```

## 接入与 API

|入口|职责|
|---|---|
|`UTEWeatherPresetDataAsset::Weather`|保存太阳 lux 和 K、天光、云雾、雨湿、风强、阵风 Hz、落灰、镜头强度和雨尘生成率。|
|`ATEWeatherController::TransitionToWeather(Preset,Seconds)`|以当前混合状态为起点；0 秒直接到达。过渡途中切目标可以连续比较。|
|`OnConstruction / Tick`|编辑器预览与运行时共用环境状态。打开实时透视视口与 Preview In Editor。|
|`TimeOfDay / DayLengthMinutes`|前者用小时，后者是走完一昼夜的分钟数；0 固定时间。|
|`RoofTraceChannel / OutdoorExposure`|判断镜头是否处于遮挡下，控制屏幕边缘和局部粒子权重。|

在正式关卡放置 Movable 方向光、天光、SkyAtmosphere、VolumetricCloud、ExponentialHeightFog 和无限范围 PostProcessVolume，每种给控制器一个明确目标。世界材质读取 `/TEShaderLibrary/_Core/MPC_Weather` 中的 `Global_RainWetness`、`Global_WindStrength`。天气 DA 中 `Global_Wetness` 对应前者；`Global_DustAmount`、`CloudCoverage`、`LensRain`、`LensDust` 由天气自己的 `MPC_Weather_Effects_01` 承载。需要积尘的表面用接收器把全局量映射到局部材质灵敏度。

## 五种天候的操作与调参

打开 `/TEWeatherSystem/Maps/L_Weather_Showcase_01`，在大纲选择 **Dynamic Weather Controller**，使用 Details → Preset 依次选择 `DA_Weather_Clear_01`、`DA_Weather_Overcast_01`、`DA_Weather_LightRain_01`、`DA_Weather_Storm_01`、`DA_Weather_DustStorm_01`。天气选择由 Details 或运行时 API 驱动。Ctrl+R 切换 UE 视口 Realtime；保留同一比较相机、时间与曝光。

1. 晴天先校准太阳方向、色温、灰阶；阴天只观察云量、天光与对比度，再动雾。
2. 小雨看地面粗糙度与雨湿映射。转暴雨时同时看叶尖和根部，`风强=max(0,基值+阵风幅度×sin(相位))`，相位每秒前进 `2π×Hz`。整株漂动优先检查植被顶点色。
3. 沙尘先以固定时刻确认远近能见度、雾色与接收面，再加镜头边缘效果。雨尘生成盒约 25 m × 25 m，以相机为中心；深度碰撞受当前相机可见几何限制。
4. 将镜头从露天移动到有顶棚的区域。相机上方约每 0.12 秒查询一次阻挡，默认 Visibility、高度约 30 m；权重以 `1-exp(-5Δt)` 收敛。镜头边缘与局部粒子渐隐，全局地表湿度继续保留。

## 故障定位

|症状|检查顺序|
|---|---|
|切 DA 后看不到变化|确认控制器在当前 World、Realtime 已开、预览启用；检查关卡重复的方向光或环境组件。|
|雨滴穿入室内|显示顶棚碰撞并核对 RoofTraceChannel，再测镜头位置过门时的 OutdoorExposure。|
|天气显示湿润而树叶静止|先读取核心集中的风强，再检查 MI 风场开关与根梢 R 梯度。|
|镜头出现雨滴而场景没有|分别检查雨生成率、Niagara 系统、视口深度和室外权重。局部粒子数量与镜头强度独立。|

[天气插件随附说明](../../../Plugins/TitanExclusion/TEWeatherSystem/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
