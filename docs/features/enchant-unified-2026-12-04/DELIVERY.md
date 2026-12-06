# 强化面板全缺口修复交付（2026-12-04 18:20）

> 用户截图(当前端,live SHA 9e2e0008)显示潜能/附加潜能面板，报"双击打开都有问题，强化流程没整理吗"。三路审计+实现，真机未验。

## 已部署
- 客户端 SHA aafc70b36295305ef38e7f52a4947c0d44ea8a59ad8d9fa16de2bad09abc9d72，T+8s一致，备份_backup_enchant_20261204_182020。产物18:19晚于所有源码，error=0。
- 服务端未改（发包号全保持原选号，服务端零改动）。

## 流程文档结论
"部分整理但不可指导修复"：唯一成体系主文档ui004-enhancement-ui-port指向旧UIEnhance/UIEnchantSkill(20族)，非当前UIEnchantUnified(27族)，覆盖率约3/7。本次补 docs/features/enchant-unified-2026-12-04/README.md（双字段模型+27↔22映射+17双击分派表）。

## G2底层根因（最关键）
一个byte字段被两套坐标系共用：EnhanceActionPacket第1字段在服务端=操作action(1红魔方..21星力/22火焰,EnhanceHandler:76-102)，在UI被当面板族family(1..27)。双击入口按服务端action选号(发包对)，同一数字被UI索引27族面板表(开窗错)。**修复=拆双字段,不是改发包号**。

## 六项修复(file:line)
- G2: UIEnchantUnified.h:89-90拆uint8_t action(发包)+family(索引);构造(action,family,node);cpp:464用action发包。17双击分支逐条传双号(灵魂石20,10/星星21,2/白金魔方3,5/锤子10,8;无专属面板的14/16/17/18/19/22统一落family13空态)。
- G1: cpp:350-374加doubleclick(面板内双击装备槽放入,清cash/mat防串料)。
- G3: UI.cpp:551 Esc白名单加ENCHANTUNIFIED。
- G4: cpp:229-278 confirm按钮三级fallback(本族→starForce→AreaButton+文字),orange-wz实测common无confirm帧坐实空长条根因。
- G5: UIItemInventory幂等三元组(action+family+node全等则makeactive保留equip_slot),覆盖7处remove+emplace。
- G7: UIItemInventory.cpp:1214锤子gate false回退emplace(10,8)空态。

## 独立核验
双字段在源码(h:89-90)、send_action用action发(cpp:464)、17分支抽查传值正确(1005灵魂石20,10/1389星星21,2)、Esc白名单(UI.cpp:551)、统一编译0 error。

## 真机未验/边界
- 17分支真机双击/发包需点测(README §7列7条用例)；orange-wz实测live仅14顶层节点(27族多数占位)；发包号服务端零改动。
- G7锤子用空态回退(资源门仍关,但窗能开);G9背景压暗来自backgrnd像素(源码级推断未改)。
- 未git commit。live SHA实时核(本次aafc70b3)。
