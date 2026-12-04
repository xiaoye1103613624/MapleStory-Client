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

## 突破（2026-11-30 16:51，用户指路 Skill/_Canvas）
- 用户指出 TMS282 的 `Data/Skill/_Canvas/` 下都是技能，并确认"新版本客户端密钥可打开"。
- 实测坐实：**6转技能像素在 Skill/_Canvas 分卷**，用新key（iv AAAAAA== + 128B DEFAULT_KEY，从 orange-wz keys.dat 解出，存 tools/_tms282_key128.b64）：
  - `_Canvas_005.wz/114.img/skill/1141500/icon` = 真PNG（iVBORw0KGgo 实证）
  - 1141500 = HexaCore `10000000 聖劍降臨` 的 connectSkill（英雄6转）
  - 6转技能id（7位 `1141500`/`1241500`…）与5转（7位 `400011001`）**不同段**，可区分
- 失败根因：之前一直在 UI.wz/_Canvas 找 HEXA 窗像素取不到，误以为key问题；实际是**选错资源目录**——技能像素在 Skill/_Canvas 不在 UI/_Canvas。
- orange-wz MCP 10012 曾断开，已用 start-mcp.bat 自行拉起恢复。
- 6转技能数据层（图标/名字/maxLevel30/connectSkill）现已全部可得，可开始构建083资源。

### HEXA窗像素源找到（17:55，用户指路 UI/_Canvas）
- 用户截图指 UI 下有 `_Canvas_000..028`（29卷，_Canvas.ini LastWzIndex|28）。用新key（AAAAAA==+128B）加载 UI/_Canvas 全29卷：顶层173个img，含 `HexaMatrixUI.img` + `VMatrixUI.img`。
- `HexaMatrixUI.img` 在 `_Canvas_002.wz`，`HexaMatrixUI.img/main/backgrnd` = 真PNG（iVBORw0KGgo 实证）。
- 即 HEXA 窗像素源已找到（之前取不到是因为在 UI.wz 找而非 UI/_Canvas 分卷）。用户全程指路正确。
- Item/Consume/_Canvas（2卷）查那8个无源id（2070014/27/28、2060007/15/17、2070026/29）仍全MISS——TMS282确实无这些道具像素。

### 资源边界（16:55 实测坐实）
- TMS282.5 客户端 `Skill/_Canvas` 8个分卷中**只有 `114.img` 一个6转技能img**（含 `1141500` 圣剑降临，真PNG已导出 build/hexa_stage/114.img 710B）。
- 其余职业 `124/134/214/224/234/314/324/334/414/424/436/514/524/534.img` **全部不存在**（get_detail MISS）。
- 即该 TMS282.5 客户端是**精简资源包，仅英雄系6转技能有像素**；HexaCore.img.xml（服务端dump）有全职业6转技能名字/data，但客户端无对应icon像素。
- 结论：083 可完整落地的6转技能像素**只有英雄 1141500 一个**；其余职业要么用占位图标、要么需用户补含全资源的客户端。禁止臆造icon。

## 诚实边界
全部为服务端 rar XML dump + Java源码 + orange-wz 静态证据；未真机抓包/点测/部署。图3/图4是TMS282参考端截图，非083当前端验收证据。
