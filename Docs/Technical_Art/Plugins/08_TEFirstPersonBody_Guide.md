# 08 · TEFirstPersonBody 双腿显示与全身阴影

需要让本地玩家低头看见靴子，同时让地面和远端观察者保留完整轮廓。角色维护一个动画源和两个本地显示层。身体姿态、视角修正与投影开关各有独立入口。

```text
full-body animation -> Body3PMesh -> remote full body / local hidden shadow
                   +-> lower-body copy -> spine subtree mask + pitch offset -> local legs
camera + local owner -------------------------------------------------------> local arms
owner change / equipment change -> refresh visibility and cast flags on descendants
```

## 建立三层

|组件|本地拥有者视图|远端观察与投影|
|---|---|---|
|Arms1PMesh|OnlyOwnerSee；跟随第一人称相机与显示动画|远端隐藏，关闭本层动态影子|
|LowerBody1PMesh|OnlyOwnerSee；复制兼容骨骼的姿态，默认隐藏 spine_03 及其子树|远端隐藏，关闭本层动态影子|
|Body3PMesh|OwnerNoSee；按设置开启 CastHiddenShadow|远端显示完整网格，完整骨架提供头、背包和四肢的影子|

给同一角色准备三个独立 SkeletalMeshComponent，将 Full 作为主动画源。保持 Lower 与 Full 的同名骨骼及参考姿态一致。上半身隐藏起点按骨架层级确定；对跨界衣领、腰带或胸挂检查蒙皮和独立材质槽。示例 DA 使用 `WaistGear` 隐藏额外遮挡件。独立装备 Actor 需建立到拥有者的 Owner 链。

## C++ 接口与调参

|入口|作用|
|---|---|
|`UTEFirstPersonBodyComponent::BindMeshes(Arms,Lower,Full)`|显式绑定，检查 bool 结果；也可用三层的同名组件标签自动发现。`UnbindMeshes` 恢复原有显示配置。|
|`SetIsLocallyControlled / UsePawnLocalControl`|手动验证本地或远端身份；恢复后从 Pawn 控制器判断。|
|`SetShadowCastingEnabled / UsePresetShadowSetting`|验证全身投影通断，再交回 DA 控制。|
|`UTEFirstPersonBodyDataAsset::GetDesiredRetraction(Pitch)`|将向下视角按开始/最大角归一化，经 RetractionCurve 得到目标后退厘米数。|
|`UpdateForPitch(ViewPitchDegrees,DeltaSeconds)`|按每秒响应率平滑逼近目标，位移沿角色局部前后轴应用于双腿层。|

标准配置从 22° 开始，85° 达到 10 cm，基础 X=-1 cm、响应率 17/s。重装从 15° 开始，80° 达到 16 cm，基础 X=-2 cm、响应率 20/s。换体型先核对正常站姿脚位，再于 −85° 看衣领是否进近裁面；先修上身遮罩与分槽，再从可见遮挡量调曲线。全身网格在本地隐藏时仍须更新动画，双腿复制才有可靠来源。

## 实测与故障定位

在 `/TEFirstPersonBody/Maps/L_FirstPersonBody_Showcase_01` 进入 PIE。按 1 看 −85° 靴子，2 看斜光下地面完整影子，3 切远端完整角色。H 换标准/重装，P 启停腿部动作，V 开关影子。每次只改变一项。用同机位 V 前后对比，头、背包、手臂、双腿的阴影都应随之变化。

|症状|优先检查|
|---|---|
|看见两套腿或双份手影|确认 OnlyOwnerSee / OwnerNoSee 及附属装备的投影；把阴影责任集中在 Full 层。|
|腿冻结，影子还在动|核对 Lower 的骨骼名、绑定返回值、全身刷新策略和动画复制顺序。|
|厚护甲仍进镜|检查隐藏骨骼是否覆盖遮挡顶点、槽名是否匹配；依次试 H 和俯仰曲线。|
|远端人物缺头|确认骨骼遮罩仅在 Lower 的姿态缓冲使用，检查远端身份与 Full 原网格。|

停止 PIE，运行 `TitanExclusion.FirstPersonBody`。查看网格标志、蒙皮近裁结果、影子像素差三类证据。[身体组件随附说明](../../../Plugins/TitanExclusion/TEFirstPersonBody/README.md)

[返回十个插件的总览](00_Plugin_Architecture_Index.md)
