# M_Master_Substrate_Cloth · 服装与装备着色规范

`/TEShaderLibrary/PBR/Masters/M_Master_Substrate_Cloth` 使用单象限 UV0 和普通 Texture2D。基础贴图随服装展开，编织微法线使用独立标量平铺。World Position Offset 留空，骨骼蒙皮及 Chaos Cloth 负责顶点运动。母材质已启用 Skeletal Mesh 和 Clothing 用途。

## 分档与预设

Low、Medium 在编译时移除原生 Fuzz，无论实例勾选状态均走 1 Slab / 8 B。High、Epic 在勾选 Fuzz 时走 1 Slab / 16 B；取消勾选后为 1 Slab / 8 B。主图的 Quality Switch 和静态布尔在两个互斥的原生 Slab 路径间作编译期选择，每个变体只有一个活动闭包。原生 Fuzz Amount、Fuzz Color、Fuzz Roughness 均接在高档闭包。湿润、微法线和发光可跨四档独立裁剪。

两个实例位于 `/TEShaderLibrary/PBR/Presets/`。下表为线性空间的实例覆盖。基础粗糙度示例以中性 ORM 的 G=128/255 计算。

| 实例 | Base_Tint | Roughness 倍率 → 中性贴图结果 | Fuzz 强度 / 粗糙度 | 编织法线强度 | 雨湿敏感度 |
|---|---|---:|---:|---:|---:|
| MI_Preset_PBR_Cloth_Cotton | (0.24, 0.205, 0.145) | 1.70 → 0.853 | 0.30 / 0.78 | 0.38 | 1.00 |
| MI_Preset_PBR_Cloth_Nylon | (0.092, 0.103, 0.075) | 1.28 → 0.643 | 0.53 / 0.48 | 0.58 | 0.70 |

生产实例将实际织纹法线绑定至 `Weave_Detail_Normal`。两个发布预设使用插件中性的默认法线，便于用同一预设匹配不同织物密度和纹向。

## 参数字典

编号为实例面板的 Sort Priority。颜色值为线性 RGB，Tint 的 Alpha 默认为 1。

| 分组 | 顺序 | 参数 | 母材质默认值及用途 |
|---|---:|---|---|
| 00_Global_Switches | 0 | bUse_Fuzz_Sheen | 开，High/Epic 微纤维掠射散射 |
| 00_Global_Switches | 1 | bUse_Weave_Detail | 开，编织微法线 |
| 00_Global_Switches | 2 | bUse_Moisture_And_Weather | 开，降雨与实例汗湿 |
| 00_Global_Switches | 3 | bUse_Emissive | 关，装备自发光 |
| 01_Base_Surface | 10 | Base_BC | T_Default_White_BC，sRGB 基色 |
| 01_Base_Surface | 11 | Base_ORM | T_Default_ORM，线性 R=AO、G=粗糙度、B=金属度 |
| 01_Base_Surface | 12 | Base_N | T_Default_Normal，切线空间中性法线 |
| 01_Base_Surface | 20 | Base_UV_Tiling | 1，基础贴图与发光 UV0 倍率 |
| 01_Base_Surface | 30 | Base_Tint | (1,1,1)，线性染色 |
| 01_Base_Surface | 31 | Base_Roughness_Mult | 1，乘 ORM.G 后钳制 |
| 01_Base_Surface | 32 | Base_Normal_Strength | 1，基础法线 XY 强度 |
| 02_Cloth_Fuzz_And_Weave | 10 | Weave_Detail_Normal | T_Default_Normal，普通可平铺法线 |
| 02_Cloth_Fuzz_And_Weave | 20 | Weave_UV_Tiling | 35，相对原始 UV0 的倍率 |
| 02_Cloth_Fuzz_And_Weave | 30 | Fuzz_Tint | (0.85,0.85,0.85)，原生微纤维颜色 |
| 02_Cloth_Fuzz_And_Weave | 31 | Fuzz_Amount | 0.35，覆盖强度，范围 0–1 |
| 02_Cloth_Fuzz_And_Weave | 32 | Fuzz_Roughness | 0.65，微纤维散射粗糙度，范围 0–1 |
| 02_Cloth_Fuzz_And_Weave | 33 | Weave_Normal_Strength | 0.5，微法线 XY 强度 |
| 03_Moisture_And_Emissive | 10 | Emissive_Map | T_Default_Black，线性 RGB |
| 03_Moisture_And_Emissive | 30 | Wetness_Sensitivity | 1，降雨响应倍率 |
| 03_Moisture_And_Emissive | 31 | Sweat_Dampening | 0，实例汗湿强度，范围 0–1，使用 AO 加重凹陷处 |
| 03_Moisture_And_Emissive | 32 | Emissive_Color_Intensity | 1，线性发光倍率 |

五个纹理槽均绑定 `/TEShaderLibrary/_Core/Textures/` 内的普通贴图。工程已有中性法线名为 `T_Default_N`，本次在同目录复制其像素和压缩设置，建立规格指定的 `T_Default_Normal`。共用的雨湿计算来自 `/TEShaderLibrary/PBR/Functions/Common/MF_Substrate_Wetness`。

## 光学求值

1. 在 `UV0 * Base_UV_Tiling` 采样 BC、ORM、N，颜色先解码到线性空间。令 `C=saturate(BC*Base_Tint)`、`r=saturate(ORM.g*Base_Roughness_Mult)`、`m=ORM.b`。纺织区的 ORM.b 应为 0，金属扣具可独立绘制。输出的漫反射率为 `Cwet*(1-m)`，正入射反射率为 `lerp(0.04, Cwet, m)`，AO 单独输出。
2. 基础和微细节法线都先将 XY 乘各自强度，归一化。微法线在 `UV0*Weave_UV_Tiling` 采样。启用时用重定向法线混合，`t=Nbase+(0,0,1)`，`u=Ndetail*(-1,-1,1)`，`N=normalize(t*dot(t,u)/max(t.z,0.0001)-u)`。关闭开关后只使用基础法线。
3. 降雨来自 MPC_Weather.Global_RainWetness。定义 `s=saturate(Sweat_Dampening)*(1-0.5*saturate(AO))`、`w=1-(1-saturate(Rain*Wetness_Sensitivity))*(1-s)`。此式允许晴天产生汗湿，AO 较低的凹陷更湿。以 w 驱动共用湿润函数的 GlobalRain 输入，LocalWetness=1，Porosity=0.85。吸湿后 `Cwet=C*(1-0.65*saturate(0.85*w))`。设 `p=saturate(w-0.35)`，`rwet=lerp(r,0.28,p)`，`Nwet=normalize(lerp(N,(0,0,1),p))`。湿润关闭时直接沿用干燥输入。
4. UE 5.8 原生微纤维光泽在本机引擎的 SubstrateEvaluation.ush 中采用 LTC sheen。对给定视线与粗糙度查询方向反照率 E，对基底散射施加透射权重 `T=1-Fuzz_Amount*E`。以积分形式表示单光源结果，`L = T*Lbase + Fuzz_Amount*Fuzz_Tint*Lsheen`。这里 Lsheen 包含该光源方向或形状对应的 LTC 求值及其归一化；平行光和矩形光使用各自的积分路径。间接照明使用方向反照率调节基底及微纤维光泽。Fuzz_Tint、Amount 与 Roughness 作为独立输入交给引擎。用视角 Fresnel 染亮基色只能近似轮廓，无法重现这种随入射光和粗糙度变化的响应。
5. 自发光为 `Emissive_Map.rgb * Emissive_Color_Intensity`，加在同一个 Slab 的 Emissive Color。发光关闭时对应贴图采样被静态裁剪。

## 移植映射

| 目标 | 布料主响应与预算 | 贴图、湿润及动画 |
|---|---|---|
| Unity HDRP | 用 Fabric Shader Graph 的 Cotton/Wool 类型作为棉和尼龙近似起点。以参考球的法线入射、掠射和不同灯光角度拟合绒毛色与强度。若项目要求数值等价，可在定制着色路径复现 LTC 的方向反照率和能量衰减 | HLSL 或 Sub Graph 复用 RNM、吸湿计算。粗糙度转 Smoothness=1−rwet。用全局浮点数和实例材质属性提供降雨与汗湿；关掉顶点位移 |
| Unity URP | 低档用 Lit，裁掉 sheen。高档通过自定义光照逐光源计算基底与 sheen，并为环境光建立相应的方向反照率近似。在项目实际使用的渲染路径验证阴影、额外灯和反射探针 | 普通 2D 纹理、切线空间法线、AO 与发光。用本地静态关键字控制织纹、湿润与发光；蒙皮和布料模拟留在几何系统 |
| CryEngine | 支持 Cloth Shader 的分支可先用 Cloth 拟合布或帆布；使用 Illum 的项目可实现低档单表面响应，高档等价实现需接入微纤维 BRDF 与基底衰减 | 根据目标版本重打包细节法线和 gloss；按相同相机、光位校准粗糙度。将降雨与汗湿映射到全局/实例控制值 |

移植时用四张图分开校准干燥基色、掠射光泽、编织法线、吸湿变暗，再比较组合效果。各引擎的缓冲布局和每像素存储应在目标平台独立计量。[Unity HDRP Fabric](https://docs.unity.cn/Packages/com.unity.render-pipelines.high-definition%4013.0/manual/master-stack-fabric.html) · [Unity URP 自定义光照](https://docs.unity3d.com/kr/current/Manual/urp/lighting/custom-lighting-introduction.html) · [CryEngine Cloth Shader](https://www.cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/1048603) · [CryEngine 5 Detail Mapping](https://www.cryengine.com/docs/static/engines/cryengine-5/categories/23756816/pages/29449936)

## 编译、画面与依赖验收

D3D12 / SM6，RTX 5070 Ti。每档独立编译母材质、两个预设及四项静态开关的全部 16 种组合。表中为两个发布预设的编译读数。Base Pass PS 取着色器映射中 Base Pass 像素着色器的最大指令数。

| 画质 | Slabs | B/px | 估算采样 | 采样器 | Base Pass PS |
|---|---:|---:|---:|---:|---:|
| Low | 1 | 8 | 4 | 5 | 343 |
| Medium | 1 | 8 | 4 | 5 | 343 |
| High | 1 | 16 | 4 | 6 | 1172 |
| Epic | 1 | 16 | 4 | 6 | 1172 |

64 个开关组合全部通过，材质编译错误与警告均为 0。启用编织法线相对基础路径增加一次纹理采样。面板全开显示 21 项；关闭四个开关时显示 11 项。插件 68 个内容包的外部出站依赖、蓝图、重定向器均为 0。Legacy 目录外的 14 个主工程资产包递归引用 Legacy 的数量为 0，代码模块按 /Script 依赖单独处理。

Lookdev 使用中央 SM_MatPreviewMesh_01。同机位分别启用 Fuzz、织纹、全局雨湿、无雨汗湿和发光，然后比较两套预设。织纹对照使用程序构造的周期经纬法线，只在测试中导入；发光使用现有共享噪波。两个发布预设均保留插件占位图。沉积汗湿在中性 AO 下仍会产生变暗，能与全局雨量区分。截图差异以 8-bit RGB 视口输出统计。

标准审查距离下，默认平铺 35 的细织纹差异接近重复截图波动。近景另做开关对照，使用同一测试法线、平铺 8、强度 1 和固定 FXAA，区分细节响应与帧间波动。织纹近景开关对照（本地 `Saved/Reports/TEShaderLibrary/Cloth/Weave-closeup.jpg`）

测试后恢复了 19 个已加载 Actor 的变换状态、审查模型材质槽、全局雨量；四个地图包 SHA-256 与测试前一致。瞬态实例随编辑器退出释放，临时纹理包已清理。RTX 3060 的 1080p、144 FPS 目标需要代表性角色场景的整帧计时。

复跑命令为 `./Tools/TechnicalArt/VerifyEnvShader.ps1 -Suite Cloth`。

完整编译与依赖结果（本地 `Saved/Reports/TEShaderLibrary/Cloth/Audit.json`） · 同机位截图（本地 `Saved/Reports/TEShaderLibrary/Cloth/Lookdev-comparison.jpg`）
