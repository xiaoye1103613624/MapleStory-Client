# 6转 HEXA 技能交付（2026-11-30 17:10）

> 数据源：TMS282.5（用户确认图3/图4来源端）+ 服务端 rar 的 HexaCore/协议源码。用户全程指路正确。

## 已完成并部署
- **6转技能资源**：从 TMS282.5 `Data/Skill/_Canvas/_Canvas_00N.wz`（共126分卷，_Canvas.ini LastWzIndex|125）导出15个职业6转技能 icon（1141500 圣剑降临 … 5341500），构建成083 GMS key 的 `114.img`~`534.img`，probe 15/15 PNG 通过，**已导入 live Data/Skill**（原名，15个）。
- **服务端脚本**：`快速转职.js` 加 SIXTH_JOB_SKILLS 表 + `grantSixthJobSkills`（changeSkillLevel 满级30，不改job）；显示层为已学5转玩家追加 `#L(jobid+2)#我要进行6转(HEXA)`；node --check OK，mvn compile EXITCODE=0。
- **客户端**：
  - `SkillBook::collect_hexaskills()`（id尾号1500、7位）+ VI(SIXTH) tab 显示6转技能（V tab仍显示5转）。
  - SkillDisplayMeta 空名兜底扩展6转（`6转技能 <id>`）。
  - 7 tab 框架（I~VI）此前已部署。
  - 隔离Rebuild EXITCODE=0，产物 `94c3bfcc6924a95637b1713a93ba62e64f9b339fd5d09c8e7496b0e69708d5fd`，实时核 live SHA 后部署，T+8s 一致，备份 `_backup_hexa_20261130_171051\`。

## 关键教训（已闭环）
- 失败根因两次：①选错目录（UI/_Canvas 找 HEXA 窗像素，实际6转技能在 Skill/_Canvas）②漏load分卷（只8个 vs 实际126个）。有效方法：读 `_Canvas.ini` LastWzIndex + 全局加载 + 用户指路。
- TMS282.5 key = iv `AAAAAA==` + 128B DEFAULT_KEY（从 orange-wz keys.dat 解出，tools/_tms282_key128.b64）；orange-wz MCP 10012 曾断，自行 start-mcp.bat 拉起。

## 未做/边界（诚实）
- **HEXA矩阵窗（图4独立UI）未做**：HexaMatrixUI.img 的像素在 UI/_Canvas（尚未成功导出），且两个决策点未裁决：①图4"分解核心/制作模式"按钮在 HexaMatrixUI.img.xml 不存在（属V矩阵概念）②6转id段三套并存。当前仅实现"VI tab 显示6转技能"，无独立矩阵窗。
- **6转技能效果**：s9 VSkill 效果框架未对齐，满级技能可下发/显示/释放，但实际伤害/buff/ForceAtom 未必正确执行——真机未验。
- **服务端需用户 mvn package + 重启**：本次只 mvn compile，jar 未打、运行服务未重启。
- **真机点测未做**：转职6转→学技能→VI tab显示→释放→伤害，全为未验项。
- 6转技能名为繁体/占位（083 String 无对应），图标/名字/等级可见。

## 下一步（用户排序）
1. 消耗类道具（弓矢/飞镖）移植——飞行体机制已查清（BulletData.cpp:30-32，图标+bullet同节点）。
2. HEXA独立矩阵窗（需先裁决图4按钮冲突+id段，并导出 UI/_Canvas 像素）。
