# 九项真机问题一次性修复交付（2026-12-01 20:51）

> 用户多轮截图列9项问题。源码/资源/编译/部署证据，**真机未验**。live SHA `b5f4229c…` T+8s一致，备份 `_backup_allfix_20261201_205031`。

## 客户端9项
1. **扩展背包拖拽/装备数量/tab对齐/slider越界**（bag-interaction-v2）：
   - 拖拽失效根因=send_cursor clicked直接withdraw无"抓起"步；补 start_drag_at+drag_icon+GRABBING（原生同款）+doubleclick取出+send_icon同窗MOVE+drop_on_stage丢弃。
   - 装备显示"0"=Icon第三参count=装备qty0；改 kind0(装备)count=-1不画数量，其余照画。
   - tab偏下=Text.draw的y非墨迹顶；改 y_for_ink_top(23) 对齐角色背包。
   - slider越界=Range(50,220)压到搜索框；改 Range(50,205)。
2. **5/6转tab混入新手技能**（skilltab-content-fix）：Job.cpp:144 get_subjob(5/6)=0→JobData(000.img)新手技能；UISkillBook.cpp 加 extra_tab 判定，5/6转只显示 collect_vskills/hexaskills，前4转零改动。
3. **tooltip信息缺失**（同上）：SkillData.cpp get_level_desc 对 common公式技能按Stats合成真实等级描述+缓存，去"Missing level description."。
4. **5转黑屏**：VSkillUseEffect 加帧尺寸守卫(>2048判不安全)+兜底Effect(BasicEff SkillUse/Teleport)，不黑屏保底视觉；0xc0000374堆损坏是独立未验问题。
5. **窗口商城UI错用**（cashshop-ui-v2）：UIWindowCashShop.cpp:133-138 把原生CSList黄边井+CSTab带叠在已烘焙的WndBg上→双重UI；删3原生节点加载，改用文档规定Tab0/Tab1板+BtClose，图标中心y对齐白格井。
6. **聊天表情入口**（chat-emoticon-entry）：UIChatBar.cpp:413-414 表情取到47x12 chatCommandMenu横条压边；改优先 BtChatEmoticon_outside(18x18)；删整组 set_active(false)/set_active(view_input) 使未激活时+号/表情仍可点。
7. **伤害皮肤UI**（damageskin-ui-fix）：live无DamageSkin节点→自绘470x400；导入文档快照 DamageSkinUI.img(139KB,43 canvas真像素,430x360)，UIDamageSkinPicker 改430x360+原生sprite四态按钮/箭头/预览背景。
8. **七彩棱镜染色**（colorprism-fix）：WIN 300x398→301x406、ROW_TOPS改{275,307,339}、live locale补tab0-5六键(英文串根因)、按钮/箭头AreaButton兜底固化；服务端 ColoringPrismStorage 永久内存降级→可恢复探活+WARN。
9. **6转tab图标自制**（hexa-tab-icon-make）：三端无原生第7帧(282实测仅0-4五帧全1x1、192最多/5、083仅0-4)；V图标基底PIL改色+叠VI→Tab6.img(721B,SHA c93f0101)跨key verify+probe 25x20/25x18；UISkillBook.cpp:333-350 tabid==6 读自制双帧。Photoshop MCP实测不可用如实回退PIL。

## 书名（本轮追加）
- UISkillBook.cpp:1149 5/6转 subid=0→skill.bookname.000="冒险家技能"；改 FIFTH→Locale("skill.bookname.v")=V技能、SIXTH→skill.bookname.hexa=HEXA技能，源码+live locale zh-CN 均已补键。

## 编译阻塞修复
- 并发会话引入 EquipTooltip.cpp:2095 C2065（REQ_ROW跨函数作用域）；lead最小修复为字面值14*2+注释，不碰其逻辑。

## 诚实边界
- 真机未验：9项+书名的视觉效果/交互均需当前端截图验收。
- 0xc0000374堆损坏（18:42/18:43崩溃）独立问题，未纳入本次修复。
- Photoshop MCP不可用，图标用PIL等价处理；像素级观感待真机确认。
- 并发会话频繁覆盖live exe/日志，验收实时核SHA（本次 b5f4229c）。未git commit。
