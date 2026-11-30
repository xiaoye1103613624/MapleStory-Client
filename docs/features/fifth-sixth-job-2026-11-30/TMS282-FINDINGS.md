# TMS282.5 HEXA 数据源调查结论（2026-11-30）

> 用户确认图3/图4来自 TMS282.5，并提示"282 orzmcp 用新版本客户端密钥可打开"。本文件记录已确证数据与两个待裁决点。

## 已确证（数据完整，来自服务端 rar 明文 XML/源码，7z 提取）
提取位置：`docs/features/fifth-sixth-job-2026-11-30/evidence/tms282/`（10文件）
- **HEXA 矩阵窗 UI**（HexaMatrixUI.img.xml，wz265/UI.wz）：7大块(core/main/hexaSkill/hexaSkillPopUp/hexaStat/hexaStatPopUp/solErdaMini)；两页签 tab:mainTab(0=HEXA核心/1=HEXA属性)；六边形槽位 skill6/mastery4/enforce4/common4 + hexaStat6环；按钮 activation/enforcement/apply/close/help/solErda。
- **6转技能核心全表**（HexaCore.img.xml wz282 + hexa-connect-skills.tsv 576行）：coreData `<coreId>` → name(繁体)/desc/maxLevel=30/connectSkill。
  - 技能核心 connectSkill = `<jobprefix>1500`（英雄1141500/圣骑1241500/黑骑1341500/火毒2141500/冰雷2241500/主教2341500/神射3141500/箭神3241500/隐士4141500/侠盗4241500/双刀4361500/船长5141500/冲锋队长5241500…）
  - 精通核心 `<jobprefix>1000`；boost/core 段 `500001xxx`/`500004xxx`；服务端 boost 判据 `50006xxxx`（HexaBoostSkillConstants.java:26,130-132）
- **协议**（Tms282HexaMatrixRequest/Translators/Handlers + HexaMatrixConstants）：C→S 0x0490/0x0491，S→C 0x0271-0x0277，子码 0激活/1强化/2属性/3权重/5preset/7/8；HexaSkill/HexaStat 数据模型；LP009D unlock 会话语义。
- **关键**：083 现有 VCore 壳(0x3770/1/2, 22B/条) **不能复用**（opcode/布局/子码/模型/会话五维全不同），需新增独立 HEXA 链路。

## 两个待用户裁决的冲突（不裁决就动手=拿错图纸施工）
1. **图4按钮冲突**：用户描述图4有"分解核心/制作模式"，但 HexaMatrixUI.img.xml 全树 276处 button/ToolTip 检索**无这两个按钮**——分解/制作属5转 V矩阵(VMatrixUI.img)。需确认图4到底是HEXA窗还是V矩阵窗，或来自更高版本。
2. **6转id段三套并存**：TMS282 dump 的 boost connectSkill 是 `500001xxx`(9位)，服务端 HexaBoostSkillConstants 判据是 `50006xxxx`(8位)，core技能是 `<jobprefix>1500`(7位)——三套不是同一id空间。083该用哪套需用户/真机确认，禁臆造。

## 资源像素获取状态（待解）
- TMS282 新key = iv `AAAAAA==` + 128B DEFAULT_KEY（已从 orange-wz keys.dat 解出并用 Python 验证；keys.dat 里"新版本客户端"条目 selected:false）。
- orange-wz MCP load UI.wz 成功(rootCount=1)但 PKG1 包内 img 节点路径取不到（多种路径均MISS）；HEXA窗XML dump 与 _Canvas XML 均只有结构/尺寸无像素（590 canvas，551 outlink到 UI/_Canvas/HexaMatrixUI.img/...）。
- 像素在 `Data/UI/_Canvas/_Canvas_000..007.wz`（加密PKG1）。用户提示"282 orzmcp用新版本客户端密钥就可以打开"——指向 MCP 侧用新key配置，但当前10012 MCP 用老配置；具体打开方式需用户指认工具/端口。
- **结论**：6转技能数据层（名字/等级/core id）不依赖像素，可先落地；HEXA窗UI像素待解决资源读取后补。

## 诚实边界
全部为服务端 rar XML dump + Java源码 + orange-wz 静态证据；未真机抓包/点测/部署。图3/图4是TMS282参考端截图，非083当前端验收证据。
