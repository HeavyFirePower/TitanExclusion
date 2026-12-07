# 05 · TEWaterSystem 水面、交互波场与角色

水体有两种可观察的高度。几何水面参与浮力、潜水和水深查询。局部 GPU 波场提供高频光学法线。测试浮标和测试像素时应分别选择对应的数据源。

```text
water box + grid + flow -> geometry surface -> height / normal / immersion
                               |               +-> movement / camera / buoyancy
camera + ripple events -> rolling RG16F ping-pong -> normal -> Single Layer Water
weather wind ----------------------------------------------^
scene depth + distance field -> absorption / caustics / foam -> surface + underwater view
```

## 接入与参数速查

|类型与接口|用法|
|---|---|
|`ATEWaterBodyActor`|Dimensions 以厘米计，原点在静水面中心，Z 向下给出水深。GridSegments 控制每边细分数；FlowVelocity 为世界 XY 的 cm/s。|
|`GetWaterSurfaceHeightAndNormalAt(P,H,N)` / `IsPointInWater(P)`|前者用与网格一致的三角形插值，返回值指示查询是否有效；后者还检查边界与底面。|
|`UTEWaterInteractionSubsystem::AddWaterRipple(P,Radius,Strength)`|输入世界位置，半径和扰动以厘米计。用落水点、接触点或移动轨迹提供多处输入。|
|`UTEWaterCameraComponent`|给实际玩家相机添加水下材质；音频订阅 OnCameraSubmergedChanged，连续浸没量驱动视觉过渡。|
|`UTEWaterBuoyancyComponent`|SamplePoints 为局部厘米坐标，DisplacedVolumeM3 是所有采样点合计的最大排水体积；根组件开启物理模拟。|
|`UTEMovementWaterBridgeComponent`|组合胶囊与 CharacterMovement。监听 OnWaterDepthChanged、OnStowWeaponChanged、OnOxygenChanged。|

## 光学与波场怎样协作

`M_Master_SubstrateWater_01` 使用原生 Substrate Single Layer Water 接 Front Material。用水面和水底深度差估计光程 L，各颜色通道透射约为 `exp(-σL)`。增加吸收系数首先改变长光程的深区。水底位置在世界空间投影两组活动焦散；深度衰减与距离场共同约束岸线泡沫。水下上望窗口的临界角约 48.6°。湖面、河道、雨洼分别从 `MI_Water_TacticalLake_01`、`MI_Water_RiverFlow_01`、`MI_Water_PuddleRain_01` 起步。

每个世界使用两张 512² RG16F 纹理轮流读写。波动方程的离散更新从邻格拉普拉斯项传播既有高度，再加扰动与衰减。格距 4 cm，覆盖 20.48 m 见方；中心按整格移动，使静止水纹固定在世界上。模拟 60 Hz，每帧最多补 4 步，每步最多 32 个扰动，队列上限 256。远处缺少局部水纹时先看滚动范围；Dedicated Server 跳过 GPU 解算。

## 关卡操作与调节顺序

打开 `/TEWaterSystem/Maps/L_Water_Showcase_01` 并进入 PIE。WASD 沿缓坡走入水中，鼠标转向，左键点两个不同位置观察波环同时扩散。游泳时空格上浮、左 Ctrl 下潜。走近橙色浮标可对照水面与刚体运动。

|状态或现象|观察量与调节|
|---|---|
|Dry → ShallowWading → DeepWading|看胶囊浸没比例与角色头部实际高度。浅/深速度倍率默认 0.78/0.48。腿部接触尾迹应随位移产生。|
|进入/退出 Swimming|进入约 80%、退出约 75%，保留迟滞避免水面反复切换。监听移动模式与收起装备回调。|
|相机穿过水线|缓慢上下跨越表面，在半浸没时查看同一帧的水上和水下部分；角色进入游泳与镜头浸没分别可测。|
|浮物抖动或翻覆|先检查根的模拟、采样点的局部位置与总体积，再调水流阻力、采样半径和阻尼。|
|岸边全白、焦散漂动|检查距离场、底部几何与深度。暂关单个光学项在同一机位读差异，避免同时调整雾、泡沫和曝光。|

停止 PIE，从 Automation 运行 `TitanExclusion.Water.Showcase`；结合 GPU 波场回读、状态回调及同机位图验证。项目资产引用限定在核心天气集与标准 Water PM 的既有方向。

[水系统随附接入说明](../../../Plugins/TitanExclusion/TEWaterSystem/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
