# Unique 道具与原型枪着色器技术白皮书

适用范围为 TitanExclusion、UE 5.8、D3D12 / SM6。两份母材质均使用物体自己的 UV0 和常规 Texture2D。一套颜色、ORM 与切线法线定义一个表面。原型枪与战术配件共享 Weapon 的硬表面着色，不需要 ColorID、迷彩或换装资源。

| 用途 | 母材质包 | 预设包 |
|---|---|---|
| 通用道具 | `/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Prop` | `/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Prop_Base` |
| 原型枪标准表面 | `/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Weapon` | `/TEShaderLibrary/PBR/Presets/MI_Preset_PBR_Weapon_Base` |

## 美术参数

所有功能开关均为默认关闭的原生 Static Switch Parameter。表中的排序数值为 UE 的 Sort Priority。Prop 有 13 项，默认显示 9 项；Weapon 有 17 项，默认显示 10 项。天气集合的全局雨量由世界提供，独立于实例参数计数。表中占位图均位于 `/TEShaderLibrary/_Core/Textures/`。

### 两份母材质共用的 01_Base_Surface

| 顺序 | 参数 | 母材质默认值 | 作用 |
|---:|---|---|---|
| 10 | Base_BC | T_Default_White_BC | sRGB 颜色，采样时解码成线性 RGB |
| 11 | Base_ORM | T_Default_ORM | 线性数据，R 环境遮蔽、G 感知粗糙度、B 金属度 |
| 12 | Base_N | T_Default_Normal | DirectX 切线法线，BC5 |
| 20 | Base_UV_Tiling | 1 | UV0 等比倍率，原点为 (0,0)，Unique 烘焙图通常保留 1 |
| 30 | Base_Tint | (1,1,1,1) | 线性 RGB 乘色，Alpha 不参与表面混合 |
| 31 | Base_Roughness_Mult | 1 | ORM.G 的非负乘数，结果钳制到 [0,1] |
| 32 | Base_Normal_Strength | 1 | 缩放解码后法线 XY，再与 Z 一同归一化 |

Prop Base 预设沿用线性中灰 Tint=(0.18,0.18,0.18)，粗糙度乘数为 0.996094，在本地默认 ORM 上得到 0.5。Weapon Base 从旧预设提取金属基材，Tint=(0.56,0.57,0.58)，粗糙度乘数为 0.28。预设以本地纯白纹理提供 G=B=1，从而得到 r=0.28、m=1；替换成业务 ORM 后以实际 G/B 为准。旧预设的顶部喷漆与剥落参数已清除。

### Prop 专属参数

| 组 | 顺序 | 参数 | 默认值 | 作用 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Weather_Response | False | 同时启用雨湿与朝上落灰，读取本地 MPC_Weather |
| 00_Global_Switches | 1 | bUse_Emissive | False | 启用 RGB 自发光采样 |
| 02_Weather_And_Emissive | 10 | Emissive_Map | T_Default_White_BC | 随自发光开关显示，复用基础 UV |
| 02_Weather_And_Emissive | 30 | Wetness_Sensitivity | 1 | 随天气开关显示，调节全局降雨作用量 |
| 02_Weather_And_Emissive | 31 | Dust_Sensitivity | 0.35 | 随天气开关显示，控制上向表面的干灰覆盖 |
| 02_Weather_And_Emissive | 32 | Emissive_Color_Intensity | 1 | 随自发光开关显示，标量控制亮度，色相来自贴图 |

### Weapon 专属参数

| 组 | 顺序 | 参数 | 默认值 | 作用 |
|---|---:|---|---|---|
| 00_Global_Switches | 0 | bUse_Detail_Normal | False | High/Epic 使用独立微法线 |
| 00_Global_Switches | 1 | bUse_Anisotropy | False | High/Epic 使用定向高光 |
| 00_Global_Switches | 2 | bUse_Emissive | False | 四档均可使用指示灯和发光刻度 |
| 02_Surface_Details_And_Emissive | 10 | Detail_Normal_Map | T_Default_Normal | 微法线，随细节开关显示 |
| 02_Surface_Details_And_Emissive | 11 | Emissive_Map | T_Default_White_BC | RGB 辐射颜色，随自发光开关显示 |
| 02_Surface_Details_And_Emissive | 20 | Detail_UV_Tiling | 10 | 细节采样 UV0 的独立倍率 |
| 02_Surface_Details_And_Emissive | 30 | Detail_Normal_Strength | 0.5 | 细节法线强度，0 得到平坦细节 |
| 02_Surface_Details_And_Emissive | 31 | Anisotropy_Intensity | 0.5 | 有符号各向异性，钳制到 [−1,1] 后乘金属度 |
| 02_Surface_Details_And_Emissive | 32 | Anisotropy_Rotation | 0° | 切线方向角，面板滑块 −180° 到 180° |
| 02_Surface_Details_And_Emissive | 33 | Emissive_Color_Intensity | 1 | 自发光亮度标量 |

Weapon 生产资产按大部件建材质槽，使用独立常规贴图，目标密度为 100–130 px/cm。以某段 UV 边为例，密度等于贴图分辨率乘归一化 UV 长度，再除以模型上相应的厘米长度。每个部件应按实际 UV 展开测量。此次 Lookdev 使用标准审查模型；没有为某个业务枪模测定密度。

## 单表面 Substrate 连接

```text
uv = UV0 * Base_UV_Tiling
C = saturate(linearBC(uv) * Base_Tint.rgb)
r = saturate(ORM.g * max(Base_Roughness_Mult,0))
m = ORM.b
N = normalize(float3(decodedN.xy * max(Base_Normal_Strength,0), max(decodedN.z,0.0001)))
DiffuseAlbedo = C * (1-m)
F0 = lerp(dielectricF0, C, m)
EmissiveColor = bUse_Emissive ? linearEmissive(uv) * Emissive_Color_Intensity : 0
```

将 DiffuseAlbedo、F0、Roughness、Normal、EmissiveColor 送入原生 Substrate Slab BSDF，ORM.R 单独接 Ambient Occlusion。干态 dielectricF0=0.04。两份母材质的 WPO 均断开。Prop 的 Slab 直接连接 Front Material。Weapon 主图区分普通与各向异性 Slab，静态开关及 Quality Switch 只让一条 BSDF 分支进入 Front Material。每个已测变体的编译闭包数均为 1。

### Prop 天气计算

取本地 `/TEShaderLibrary/_Core/MPC_Weather` 的 Global_RainWetness。把切线空间 (0,0,1) 转为世界方向，取其 Z 作为朝向依据；落灰不随贴图微法线起伏翻转。

```text
rain = saturate(Global_RainWetness)
w = saturate(rain * Wetness_Sensitivity)
d = saturate(Dust_Sensitivity) * saturate(worldSurfaceNormal.z)^2 * (1-rain)
C' = lerp(C * (1-0.28*w*(1-m)), (0.30,0.275,0.23), d)
r' = saturate(lerp(lerp(r,0.11,w),0.84,d))
m' = m * (1-d)
dielectricF0' = lerp(0.04,0.02037,w*(1-d))
```

用调整后的值计算 DiffuseAlbedo 和 F0。湿润降低粗糙度并使非金属变暗，干燥朝上的区域趋向灰尘的颜色与粗糙度。0.02037 近似空气/水界面的法向入射反射率。该计算描述单一有效表面，不模拟有厚度水膜的界面多次反射。天气分支无额外纹理采样。

### Weapon 细节与定向高光

High/Epic 以 `UV0 * Detail_UV_Tiling` 解码细节法线 D，按强度缩放其 XY 后归一化。与基础法线 B 使用重定向法线混合。

```text
t = B + (0,0,1)
u = normalize(float3(D.xy * max(strength,0), max(D.z,0.0001))) * (-1,-1,1)
N' = normalize(t * dot(t,u)/max(t.z,0.0001) - u)
Anisotropy = clamp(Anisotropy_Intensity,-1,1) * m
theta = radians(Anisotropy_Rotation)
Tangent = (cos(theta),sin(theta),0)
```

方向以网格的 UV 切线基为参考。跨 UV 岛需要连续拉丝时应对齐切线方向。Low/Medium 从质量开关直接选择基础法线与普通 Slab，即使实例打开两个特写开关，也会剔除微法线采样和各向异性求值。

## 跨引擎移植

| 接口 | Unity URP / HDRP | CryEngine |
|---|---|---|
| 三张基础图 | 在 Shader Graph Sub Graph 或 HLSL Include 中按 RGB 解包 ORM。输出 Occlusion 与 Smoothness=1−r。HDRP Mask Map 需重排源通道或在图内显式采样。 | 在项目 PBS 材质程序解包 ORM，提供漫反射色、镜面 F0、法线和光滑度。 |
| F0 与湿润 | 使用能接收显式 specular 的着色目标保留湿态介电 F0。世界级 uniform 提供 rain，按目标上轴计算积灰。 | 将降雨写入帧常量，在表面求值中按世界上向和金属度计算雨湿、灰尘与有效 F0。 |
| 微法线 | 在切线空间执行同一 RNM，再连接 Normal。按目标导入器的手性转换一次绿色通道；使用材质本地关键词裁剪采样。 | 使用同一切线基解码两张法线，在转换至世界空间前完成重定向。 |
| 定向高光 | HDRP 可使用各向异性材质目标的 Tangent 和 Anisotropy。URP 若使用常规各向同性 Lit，低档可回退普通响应；高档要复现方向高光，需使用能读取旋转切线的定向 BRDF。 | 由项目分支支持的各向异性 BRDF 接收有符号强度和旋转切线。普通 PBS 材质可实现低档分支。 |
| 自发光与质量 | 线性 RGB 乘强度后接 Emission，质量关键词和功能关键词在纹理查找前选路。 | 在自发光路径输入线性辐射颜色，按实际物料组合编译启用的质量与功能变体。 |

在目标引擎使用哑光电介质、金属高光、朝上干灰和旋转 90° 的切线进行同机位核对。曝光、色调映射和法线导入设置应与参照环境对齐。[Epic Substrate 材质](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-substrate-materials-in-unreal-engine) · [Unity HDRP 各向异性](https://docs.unity3d.com/cn/Packages/com.unity.render-pipelines.high-definition%4010.4/manual/master-stack-stacklit.html) · [CryEngine PBS](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/44959244)


## 四档实测指令与采样预算

UE 5.8、D3D12 / SM6、RTX 5070 Ti。每档包含 2 份母材质、2 个已保存预设和全部 12 种功能开关组合，共 64 项。每格依次为 **采样器数 / 估算纹理采样次数 / Base Pass PS 指令数 / Substrate B 每像素**。PS 数取当前已编译 Base Pass 像素着色器的最大值。

| 对象或活动功能 | Low | Medium | High | Epic |
|---|---:|---:|---:|---:|
| Prop master | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Prop preset | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Prop Off | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Prop Weather_Response | 4 / 3 / 324 / 8 | 4 / 3 / 324 / 8 | 4 / 3 / 324 / 8 | 4 / 3 / 324 / 8 |
| Prop Emissive | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 |
| Prop Weather_Response+Emissive | 5 / 4 / 331 / 8 | 5 / 4 / 331 / 8 | 5 / 4 / 331 / 8 | 5 / 4 / 331 / 8 |
| Weapon master | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Weapon preset | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Weapon Off | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 |
| Weapon Detail_Normal | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 5 / 4 / 327 / 8 | 5 / 4 / 327 / 8 |
| Weapon Anisotropy | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 5 / 3 / 1335 / 20 | 5 / 3 / 1335 / 20 |
| Weapon Emissive | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 |
| Weapon Detail_Normal+Anisotropy | 4 / 3 / 307 / 8 | 4 / 3 / 307 / 8 | 6 / 4 / 1355 / 20 | 6 / 4 / 1355 / 20 |
| Weapon Detail_Normal+Emissive | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 6 / 5 / 334 / 8 | 6 / 5 / 334 / 8 |
| Weapon Anisotropy+Emissive | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 6 / 4 / 1350 / 20 | 6 / 4 / 1350 / 20 |
| Weapon Detail_Normal+Anisotropy+Emissive | 5 / 4 / 315 / 8 | 5 / 4 / 315 / 8 | 7 / 5 / 1370 / 20 | 7 / 5 / 1370 / 20 |

Prop 四档和全部功能组合均为 1 Slab / 8 B。Weapon 的 High/Epic 各向异性将每像素表面数据增至 20 B；该路径只有 1 Slab。两种材质在默认配置下均为 3 次估算纹理采样、307 条 Base Pass PS 指令。上述数据是着色器预算。RTX 3060 的 1080p 整帧 6.94 ms 目标尚无目标卡计时。

## Lookdev 对照与资产质检

在 L_Lookdev_Master 的中央审查模型上使用瞬态实例，固定 1280×720 视口和相机。基础色、ORM、基础法线和发光对照来自 Shared_Libraries 的 FortStoneWall 组；细节法线来自 MudPlaster 组。为使各向异性的方向可见，金属对照把 ORM 临时切为插件本地纯白，固定粗糙度 0.31。图中展示的是着色响应。全局降雨在干灰和雨湿对照中分别设为 0 和 1，完成后恢复原值。

四个地图包的 SHA-256、全部已加载 Actor 的变换和审查模型各材质槽均已核对。测试实例只存在于编辑器瞬态包，关闭测试进程后释放。

从项目根目录执行以下 PowerShell 命令可重跑编译与依赖检查。脚本使用本工作站 UE 5.8 编辑器和 TELookTools 审计模块，可用 -Editor 或 -AuditPlugin 指定其位置。

```powershell
& ./Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Unique
```

完整审计记录（本地 `Saved/Reports/TEShaderLibrary/Unique/Audit.json`） · 同机位材质对照（本地 `Saved/Reports/TEShaderLibrary/Unique/Lookdev-comparison.jpg`）
