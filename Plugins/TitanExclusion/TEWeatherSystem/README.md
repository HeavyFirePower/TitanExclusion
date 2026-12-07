# TitanExclusion 动态天气系统
UE 5.8 · Win64 · D3D12 / SM6

## 安装与预览
项目启用 Niagara 与 TEShaderLibrary 后，将 TEWeatherSystem 整个目录放入项目 Plugins/TitanExclusion，打开编辑器。原生 C++ 模块可随项目重新编译。打开 `/TEWeatherSystem/Maps/L_Weather_Showcase_01`，选中大纲中的 **Dynamic Weather Controller**。在 Details 的 Preset 中选择 Presets 下任一天气。启用 Realtime 与 Preview In Editor，即可在透视视口观察变化。用固定相机 **Weather comparison camera** 比较画面，进入带顶棚区域查看镜头效果淡出。

## 接入业务关卡
放置一个 TEWeatherController、一盏可移动方向光、一盏可移动天光、一个 SkyAtmosphere、一个 VolumetricCloud、一个 ExponentialHeightFog 和一个无界 PostProcessVolume。控制器自动绑定这些组件。每个关卡为其提供唯一的对应组件。用 TimeOfDay 指定小时，DayLengthMinutes 为零时保持当前时刻，为正时按指定分钟数走完一昼夜。

原生接口 `Controller->TransitionToWeather(TargetPreset, DurationInSeconds)` 从当前混合状态开始过渡，时长为零时立即切换。五个数据资产各自定义太阳照度与色温、天空光、云量、雾、风与阵风、湿度、落灰、镜头雨尘以及每秒生成粒子数。

## 渲染与材质接口
封版 `/TEShaderLibrary/_Core/MPC_Weather` 提供 `Global_RainWetness`、`Global_WindStrength`。天气预设的 `Global_Wetness` 写入前者。天气插件自有 `MPC_Weather_Effects_01` 提供 `Global_DustAmount`、`CloudCoverage`、`LensRain`、`LensDust`。验证关卡的地面和植被实例分别继承封版 Prop 与 Foliage 预设，示范落灰的 TEWeatherDustReceiver 将当前落灰量映射到自身动态实例的 Dust_Sensitivity。植被使用从根到叶尖的顶点色 R 权重。

雨尘在相机周围 25 m × 25 m 范围生成，世界空间速度随阵风变化。雨使用 GPU 场景深度碰撞，低速撞击时切换为水环外形。深度碰撞依赖当前相机可见表面。室内屋顶须阻挡控制器的 RoofTraceChannel，默认 Visibility，检测高度默认 30 m。室内遮挡只影响局部雨尘和镜头，全局材质湿度持续。镜头中心矩形区域保持原始场景颜色。目标机型的整帧 6.94 ms 指标须在 RTX 3060 12GB 上实测。
