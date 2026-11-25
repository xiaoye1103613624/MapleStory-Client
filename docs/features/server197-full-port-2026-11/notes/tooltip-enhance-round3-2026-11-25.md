# 装备 tooltip 强化区 第三轮修复 + 19 维火花下发（2026-11-25）

## 用户反馈的 5 项（本端截图，默认当前端）

1. 装备经验条（ITEM LEV/EXP 进度条）原生没有 —— 要求移除
2. 名称与顶部星、末行与底边都顶满 —— 要求上下留白
3. 图标右上紫蓝菱形 —— 问是什么、原生是否为边框
4. 「灵魂爆发/灵魂治愈」是什么
5. 除潜能/附加/星之力外的其他强化词条

## 取证结论（带依据）

- **经验条**：原生 `UIToolTip.img` 的道具等级/经验只有文字行；`GrowthInfoGauge` 属另一处 UI。→ 移除误加的图形进度条（主窗+对比窗）。
- **边距**：背板 padding 仅 6px 导致星排贴顶/末行贴底。→ 提到 12px（`TOOLTIP_VPAD`），主窗+对比窗共用。
- **品级角标**：取证 `UI_003.wz/UIWindow.img/Item/Grade/0..5/0`：0..2=7×7 色点(绿/蓝/紫)，3..5=34/36px 柔光晕(灰/蓝/紫)。本端此前用内嵌 BGRA(EquipGradePixels.h)画成硬边菱形。→ 新增 `grade_native_tex[6]` 优先用原生 canvas，缺资源回退内嵌。它**就是品级角标**，原生叠在图标框右上，不是边框。
- **灵魂爆发/灵魂治愈**（subagent audit-soul-enhance-lines 取证）：杜撰文案。197 权威 soul=技能名：`getSoulSkill()`=itemId%1000+1 → `SkillOption.img/skill/<n>/skillId`=80001377..80001386，10 个 Boss 魂技能名（String.wz/Skill.img.xml）：蝙蝠怪之地狱火/暗黑龙王之火焰喷射/莱格斯突击/…/阿尼之审判。→ `equip.soul.1..10` 四份 locale 全替换为权威技能名。
- **其他强化词条**：192 tooltip 能确证的强化容器只有 Star、AddOption（潜在/附加/星之力，均已实现）；火花/宝珠 s9 走单代表 id（已显示）。19 维 NirvanaFlame 值**此前只在 DB、不进 equip 包**。用户拍板"新增协议下发19维并显示"。

## 实现

- 服务端 `PacketCreator.addItemInfo`：装备块最末尾（addLimitNum 之后）追加 `0xF9` marker + 19×short（`getNirvanaFlame().getXxx()`），**不平移任何已有字段**。
- 客户端 `Equip.h/.cpp`：构造尾部追加 marker + 19 int16（默认 0）+ getter（含 4 camelCase 别名）；`ItemParser.add_equip`：读完 limitBreak 后按长度门控 `marker==0xF9 && length>=38` 读 19 short；`Inventory.h/.cpp` add_equip 透传。
- `EquipTooltip`：新增 `build_flame_lines()`，19 维逐维非零才出行，文案 `equip.flame.<key>` +「 +N」，标题 `equip.flame.title`；主窗+对比窗构建/measure/draw 全链路接入。
- locale 四份（repo+live × zh/en）：新增 `equip.flame.*` 19 条 + title；soul 1..10 换权威技能名。

## 验证与声明

- 服务端 `mvn -o compile` 0 error；客户端隔离 obj 全量构建 EXITCODE=0、0 error；产物 SHA `3b2e2c84…`（部署时实时核对）。
- 16→19 字段顺序两端逐项核对一致（见 impl-flame-protocol 报告），marker 在 19 short 之前。
- **未真机点测**：19 维发包/渲染、soul 文案、品级角标替换均为源码/编译证据，需上游戏截图（本端）复核。
