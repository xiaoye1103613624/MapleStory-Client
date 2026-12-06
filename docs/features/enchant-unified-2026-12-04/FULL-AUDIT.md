# 强化面板双击+流程完整性审计（2026-12-04 17:43）

> 用户截图（当前端,live SHA 9e2e0008）显示"潜能/附加潜能"面板（放入装备后重洗），报"双击打开都有问题，强化流程没整理吗"。两路READ-ONLY审计。真机未验。

## 一、流程文档完整性：部分整理，不可指导修复
- 唯一成体系主文档 ui004-enhancement-ui-port-2026-11/README.md(154行)+CONTRACT.md(86行，20族action表)，描述的是旧UIEnhance/UIEnchantSkill，非当前 UIEnchantUnified(27族)。
- 七段链骨架源码可追(双击→选装备→放材料→确认发包→服务端校验→回包→结果展示)，但文档覆盖率约3/7且指向旧UI；6大子流程(卷轴/星星/潜能/附加潜能/锤子/保护符)仅碎片文档。
- 无一篇专述 UIEnchantUnified 27族统一面板端到端流程。

## 二、截图身份
- 两个截图是同一个类 UIEnchantUnified 的 family 5(潜能)/family 6(附加潜能)，逐字证据 cpp:109-110 "潜能：放入装备后重洗"/"附加潜能：放入装备后重洗"。不是两个窗，是同一个类换action。
- 继承 UIDragElement<PosENHANCE>,TYPE=ENCHANTUNIFIED,FOCUSED=false,TOGGLED=true。

## 三、11条缺口（file:line）
| # | 级 | 根因 |
|---|---|---|
| G1 | P0 | UIEnchantUnified类内无doubleclick/send_cursor，只有send_icon拖放+E键；面板内双击装备槽无响应 |
| G2 | P0 | **族id双表冲突**：UIEnchantUnified.cpp:53-83 FAMILIES(1=common/2=星力/3=卷轴/5=潜能/6=附加潜能) vs EnhanceHandler.java:76-102 CONTRACT(1=红魔方/2=黑魔方/3=白金/5=白魔方)。send_action(:406)把family直接当action发→打开错窗/走错分支 |
| G3 | P1 | ENCHANTUNIFIED未进Esc白名单(UI.cpp:486-548)，靠close_top_window兜底 |
| G4 | P1 | 确认按钮空长条=fallback末端AreaButton无贴图无文字(:223-229/:250-251)或MapleButton缺normal/0帧 |
| G5 | P1 | 重复双击无条件remove+emplace(UIItemInventory.cpp:996/1092/1265/1327)重建实例→已放装备归零；仅:1143-1148一处幂等 |
| G6 | P1 | TOGGLED=true+pre_add返回end()不构造+removing守卫→特定重入路径只toggle旧窗族不变 |
| G7 | P0 | 双击557锤子无反应：open_window_gated在usable(root)假时UiWindowOpen.h:27直接return跳过emplace |
| G8 | P2 | UIViciousHammer进窗后!has_assets直接return无空态提示(:97-100) |
| G9 | P2 | 背景半透明压暗=null独立modal dim,来自backgrnd节点像素(:201-208/:327-330),源码级推断未orange-wz取证 |
| G10 | P3 | 工作树未提交diff只改live标志但全文无.live引用,对运行无影响 |
| G11 | 边界 | orange-wz未挂载/192原生回调加壳不可取证/真机双击未点测 |

## 四、下一步抓手
G2族id unification是底层根因，其余交互补丁排在它后面。需先统一UI族表与协议action表映射（27族↔服务端真实支持的action），再修G1/G5/G7交互，再补端到端文档。
