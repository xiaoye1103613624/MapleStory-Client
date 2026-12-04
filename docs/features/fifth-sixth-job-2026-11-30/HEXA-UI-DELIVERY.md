# HEXA 矩阵独立窗交付（2026-11-30 18:17）

> 用户选"完整做独立窗+资源+协议+交互"，实际交付为**独立窗视觉壳+只读展示**（协议/交互降级，见边界）。全为源码/资源证据，未真机点测。

## 已完成并部署
- **资源**：从 TMS282 `UI/_Canvas/_Canvas_002.wz/HexaMatrixUI.img` 导出19个顶层块（core/main/hexaSkill/hexaStat等），跨key零IV→GMS TSPHKw==，probe 真PNG（背景862×624、页签176×35、核心动画315×353、属性背景822×543），**已导入 live Data/UI/HexaMatrixUI.img**（23.4MB，sha16 77a620e49032f4f0）。
- **UI窗**：新建 `IO/UITypes/UIHexaMatrix.{h,cpp}`——背景+两页签(HEXA核心/属性)+六边形槽(从 skillbook.collect_hexaskills() 动态填6转技能icon)+关闭按钮+状态提示；UIElement::Type 加 HEXAMATRIX（触发全量Rebuild）。
- **入口**：`Util/FeatureRegistry.cpp` 加 `@hexa` 命令（仿 @vmatrix）。
- 隔离Rebuild EXITCODE=0，产物 `1ccf0d29504cf5990d28602bfea350ffa4177a5e76250d203ccb1879c9dd6fdd`，实时核live SHA后部署，T+8s一致，备份 `_backup_hexaUI_20261130_181703\`。

## 降级/边界（诚实）
1. **交互未做（关键）**：用户选"完整交互"，但服务端 s9 没有 HEXA 核心下发协议（TMS282 用 C→S 0x0490/0x0491、S→C 0x0271-0277，完整变长表；083 VCore壳0x3770/1/2五维不兼容）。在服务端未实现前，窗只能展示已学技能，**激活/强化按钮无实际功能**（未伪造协议）。这是相对用户选择的降级——服务端配套是硬前置。
2. **服务端未改**：s9 未加 HEXA 下发；6转脚本 grantSixthJobSkills 只给技能满级，不给"核心"。
3. **真机未点测**：@hexa 开窗、页签切换、图标显示均未真机验证。
4. **六边形槽坐标**：用 TMS282 hexaSkill/slotPos 的 skill 6槽坐标，但只画已学6转技能icon（无核心等级/状态边框）。
5. live exe 当前 `1ccf0d29…`（并发会话可能覆盖，声明时实时核对）。

## 下一步（若要完整交互）
- 服务端：加 HEXA 核心模型+DB+下发协议（TMS282 Tms282HexaMatrixTranslators 字段布局为参考，但需适配 s9 opcode 表）。
- 客户端：HexaPackets/HexaState/HexaHandlers + 激活/强化交互发包。
- 这是独立大工程，需用户确认投入。
