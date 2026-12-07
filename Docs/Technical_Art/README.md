# 《泰坦禁区》技术美术文档

制作前查阅 [3.1 美术生产与技术验收标准手册](TA_Standard_3.1_Art_Production_Manual.md)，提交资产前逐项核对 [3.2 美术资产提交前自查 Checklist](TA_Checklist_3.2_Asset_Submission.md)。母材质白名单和预算以 3.1 第 5 节为准。

## 着色器白皮书

| 业务品类 | 技术规范 |
| --- | --- |
| 环境与建筑模块 | [分层环境材质](TA_Spec_Env_Layered_Shader.md) |
| 户外地形 | [地形绘制层与物理材质输出](TA_Spec_Landscape_Shader.md) |
| 道具与武器 | [独立 UV 道具与武器材质](TA_Spec_Prop_Weapon_Shaders.md) |
| 载具 | [载具表面与涂层](TA_Spec_Vehicle_Shader.md) |
| 服装 | [织物与绒毛](TA_Spec_Cloth_Shader.md) |
| 皮肤 | [皮肤与次表面散射](TA_Spec_Skin_Shader.md) |
| 玻璃与光学 | [玻璃与视差投影](TA_Spec_Glass_Optics_Shader.md) |
| 贴花与植被 | [DBuffer 贴花与双面植被](TA_Spec_Decal_Foliage_Shaders.md) |

## 本地工作区资料

3.1 中标有“本地工作区”的入口在团队工作区内可用。插件学习手册位于本目录的 `Plugins/`，3.3 硬表面制作手册位于 `TA_Standard_3.3_Weapon_HardSurface_Manual.md`，配图位于 `Images/`。这些资料和配图生成脚本按项目约定由 Git 忽略。

白皮书中以 `Saved/Reports/` 开头的路径均从工程根目录计算，指向本机巡检报告或 Lookdev 截图。
