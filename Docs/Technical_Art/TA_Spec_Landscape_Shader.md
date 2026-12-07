# 《泰坦禁区》户外 Landscape 地形着色规范

UE 5.8 · D3D12 / SM6 · 2026-12-07 · 适用对象为原生 Landscape 及其 Streaming Proxy。

## 1. 交付资产与分工

| 资产（相对 /TEShaderLibrary/） | 职责 |
|---|---|
| `PBR/Masters/M_Master_Substrate_Landscape` | 不透明 Surface。六个绘制层共享一个原生 Substrate Slab，直连 Front Material，WPO 断开。 |
| `PBR/Functions/Environment/MF_Landscape_DistanceBlend` | 根据绝对世界位置和相机位置产生两套平铺坐标与一个连续距离权重。 |
| `PBR/Presets/MI_Preset_PBR_Landscape_Standard` | 标准业务父实例。近景每米平铺一次，远景周期放大八倍。 |
| `PBR/PhysicalMaterials/Landscape/PM_Landscape_*` | 六个独立物理材质对象。碰撞查询可按对象身份分派反馈。 |
| `_Core/Textures/Landscape/` | 原生 Landscape 编译器使用的 2D 与 2D Array 权重格式占位纹理。 |

## 2. 绘制层与物理材质

三个原生 `LandscapeLayerBlend` 分别混合底色、ORM 与切线法线。三个节点采用相同层名、次序及 `LB_WeightBlend`。六个 `LandscapeLayerSample` 直接将同名绘制权重接入独立的 `LandscapePhysicalMaterialOutput`。地表的颜色、雨量、视距和宏观变化均不会改变碰撞层归属。

| 绘制层 | 实例参数组 | 物理材质 |
|---|---|---|
| `Layer_01_Dirt` | `01_Layer_01_Dirt` | `PM_Landscape_Dirt` |
| `Layer_02_Gravel` | `02_Layer_02_Gravel` | `PM_Landscape_Gravel` |
| `Layer_03_Asphalt` | `03_Layer_03_Asphalt` | `PM_Landscape_Asphalt` |
| `Layer_04_Sand` | `04_Layer_04_Sand` | `PM_Landscape_Sand` |
| `Layer_05_Mud` | `05_Layer_05_Mud` | `PM_Landscape_Mud` |
| `Layer_06_GrassBase` | `06_Layer_06_GrassBase` | `PM_Landscape_GrassBase` |

在业务关卡给 Landscape 指定由标准预设派生的 MI。在 Paint 面板按上表建立六个使用权重混合的 Target Layer，业务 Layer Info 存入该关卡所属的 /Game/ 目录。先用 Dirt 填满初始地形，再绘制其他层。修改权重后执行 Build Landscape Physical Material，并启用碰撞查询的 Return Physical Material。需要不同 Surface Type 枚举的项目可在业务集成时建立映射，本库提供六个可区分的对象。

## 3. 近远景采样与天气

设世界位置为 P，相机位置为 C，单位均为厘米。每层平铺标量为 K，公共远景周期倍率为 S。函数输出基础近景 UV、远景 UV 和距离权重，各层再对两套 UV 同乘 K。

```text
UV_near = P.xy / 100
UV_far  = UV_near / max(S, 1)
start   = max(Near_Distance_cm, 0)
end     = max(Far_Distance_cm, start + 1)
alpha   = smoothstep(start, end, length(P - C))
channel = lerp(sample(UV_near * K), sample(UV_far * K), alpha)
```

分别采样同层 BC、ORM、N 后混合其采样值，避免移动相机时纹理图案滑移。三个通道共用距离权重。世界平面映射适合地表，近垂直崖壁会产生拉伸。宏观变化取世界 XY 除以 Macro_Size_cm，叠加三个方向的低频正弦并使用 Macro_Strength 调节底色幅度。天气读取 `_Core/MPC_Weather.Global_RainWetness`，复用 `MF_Substrate_Wetness` 调节底色、粗糙度和法线。ORM.R 接 AO，ORM.G 提供粗糙度，ORM.B 控制金属度。湿润后的颜色乘 1−Metallic 后进入漫反射，F0 在 0.04 与湿润底色间按 Metallic 插值。

## 4. 实例参数字典

| 同级组 | 优先级与参数 | 标准值与使用方式 |
|---|---|---|
| `00_Global_Switches` | 0 · `bUse_Distance_AntiTiling` | 开。关闭时只使用近景平铺。 |
| 六个绘制层，各自独立 | 10 · `<Layer>_BC`，11 · `<Layer>_ORM`，12 · `<Layer>_N` | 依次绑定插件内 T_Default_White_BC、T_Default_ORM、T_Default_N。BC 使用 sRGB，ORM 使用线性 RGB，法线使用 Normalmap。使用普通 2D 平铺纹理。 |
| 六个绘制层，各自独立 | 20 · `<Layer>_UV_Tiling`，30 · `<Layer>_Tint` | 1.0，线性白。K 为每米重复次数，实例中填写正数。 |
| `07_Distance_AntiTiling` | 20 · `Far_Scale`，30 · `Near_Distance_cm`，31 · `Far_Distance_cm` | 8.0，1500 cm，10000 cm。15 m 内取近景采样，100 m 外取远景采样。 |
| `08_Macro_And_Weather` | 20 · `Macro_Size_cm`，30 · `Macro_Strength`，31 · `Roughness_Mult` | 3200 cm，0.12，1.0。宏观强度设为 0 时取消颜色调制。 |
| 同上 | 32 · `Wetness_Sensitivity`，33 · `Soil_Porosity`，34 · `Puddle_Roughness` | 0.8，0.55，0.12。湿度响应为 saturate(全局雨量 × 局部灵敏度)。 |

## 5. 性能、依赖与验收

Low、Medium、High、Epic 的表面存储预算均为 **1 Slab / 8 B/px**。六个绘制层在 BSDF 之前混合。实景着色成本另取决于每组件的活动绘制层及纹理采样。开启距离混合时，每个活动层有三组双尺度采样，六层合计最多 36 个地表采样位置，另计地形权重读取。关闭时为每层三个地表采样位置。纹理使用共享 Wrap 采样器。144 FPS 整帧目标仍以 RTX 3060 12 GB 的标准实机测试关卡验收。

原生 Terrain 权重节点会将两种格式占位纹理记录到材质包。移植时须同步工程 Config/DefaultEngine.ini 的 [/Script/Engine.Engine] 段，将 WeightMapPlaceholderTextureName 指向插件内 T_Landscape_WeightPlaceholder，将 WeightMapArrayPlaceholderTextureName 指向 T_Landscape_WeightArrayPlaceholder。数组的源切片也位于插件内。这两个设置对整个工程的 Landscape 生效；组件仍使用各自绘制出的权重图。编辑器重启后生效。

执行 Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Library，核对四档 quality 报告内的 slabs、bytes、wpo、physicalMaterials 以及开关两种编译排列。TETechnicalArt 的 Rule 03、12、13 分别核对封版父链、原生 Front Material 和参数命名。将实际涂有六层的组件作为额外验收对象，检查最终材质排列和物理材质构建结果。

## 6. 本次实测记录

在四个独立 D3D12/SM6 渲染进程中，各创建一个 63 × 63 四边形的实际 Landscape 组件，同时分配六个绘制层。每档均读取到 1 Slab、8 B/px 和已完成的组件着色器。碰撞材质构建后回读 64 × 64 字节索引图，沿六条色带中心依次读到 1、2、3、4、5、6，对应 Dirt 至 GrassBase 的六个物理材质对象。母材质 137 个表达式、距离函数 12 个表达式均可从输出追溯。

地形母材质、标准预设及从预设派生的临时业务实例均通过 Rule 03、12、13。四档全库编译与文件哈希见 Saved/Reports/TEShaderLibrary/Landscape/LandscapeAudit.json。临时地形位于内存世界，业务巡检用实例于验证后移除。
