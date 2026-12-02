# 客户端 UI/功能 多问题修复 · 完整交付文档（2026-12-01）

## 方法论遵守（用户 2026-12-01 立规矩）
每项均先 Angel IDA / MinMS / 完整源码取证 → 逐条行号级根因 → 有铁证的才改 → 需真机/拍板的不臆造。UI 组件坐标对齐原生（Angel 1x 坐标），不推演估算。开发文档见 DEVELOPMENT-PLAN.md。

## 部署基线
- 客户端 SHA `0228b2ae` 五处统一（live + build-nxcache-perf + build-mesomarket-verify-out + build-eight-issues + build-lead-final）。
- 编译 EXITCODE=0。真机未点测，不宣称已修复。

## 追加修复（用户拍板后，2026-12-02）
- **退出确认恢复 WZ 位图**（用户拍板）：IDA `sub_5FC272@0x5FC272` → `YesNo(53)` 钉死原生用 `Notice/text/CONFIRM_EXIT(53)`。UILoginNotice.cpp UIQuitConfirm 构造加载该位图、draw 位图为主+locale兜底。**重要差异**：live text/53 是英文"Are you sure you want to exit?"，参考端中文"一定要出吗？"在 live 67帧不存在（CMS本地化差异）——恢复后中文端显示英文位图，若要中文需从参考端导入中文帧（走 AGENTS.md §3.1 转key）。
- **手册卡片语义补齐**（用户拍板）：真图标 `ItemData::get(2380000+suffix).get_icon(true)`（iconRaw）替代 i%8 书封循环、收集张数数字1-5、满5奖牌从左下（原右上）、删窗底无条件fullMark、仅owned卡可选中/设封面。card_icon_cache 用 mutable（const draw 懒加载）。
- **卡片buff语义**（用户问"双击成buffer实际带增益吗"）：取证结论=**带真实增益且是官方原生**——280/343张卡带stat，星光精灵卡(2382020)只在Cloud Park加Speed+1（地图条件被动buff，非图鉴套装）；三端均无集卡套装buff。结论：维持双击使用加buff（原生），不改服务端开关。图鉴套装buff不存在。

## 已修复项（有 IDA/源码铁证）

### ① 宠物移动速度变慢 —— PET_OWNER_SPEED 位三重断点（根因，非本轮回归）
- 取证：常量/公式与 MinMS 逐字一致（PetLook.cpp:99-104），本轮瞬移改动不碰宠物链。断点是 attribute 位：
  - ItemParser.cpp:62 `recv.skip(18)` 吞掉 attribute → 改照 MinMS:65-77 解析 `attribute`（read_long+read_short(attribute)+read_short(skill)+read_int(remain_life)+read_short）。
  - Pet.h/cpp 加 attribute 字段+get_attribute()；Inventory.h/.cpp add_pet 加 attribute 参数。
  - MapObjectHandlers.cpp:533 硬编码 0 → 从背包 `find_pet_by_unique_id()->get_attribute()` 取。
- Char::add_pet(:486-491) 早已把 attribute 传 PetLook，链条后半本就通。
- 效果：带 PET_OWNER_SPEED(0x01) 的宠物恢复全速跟随，不再恒走 45% cap。

### ② 技能 tooltip 等级文字倒置 + 底留白缺失
- 取证 Angel CUIToolTip::SetToolTip_Skill@0x8f25d0 / sub_8F2C31@0x8f2c31 + MinMS SkillTooltip.cpp:156-201：原生/MinMS 等级文字在白线下 8px，底部留白 +16/+20。
- 当前端 SkillTooltip.cpp:198 白线 y=10、:200 文字 y=0（文字画在白线上方，倒置）→ 改白线 y=4、文字 y=12；:141 desc_height +11→+16、:144 max(...,85→92)、:145 height +16 底留白。
- 描述溢出：当前源码 wrap=196 按几何够用，子代理推不出溢出，疑旧 exe；未盲改，待真机新截图。

### ④ buff 图标 hover tooltip（功能缺口，原生有本端无）
- 取证 Angel CUIToolTip@0x8e49b5 + MinMS UIBuffList；原生 CTemporaryStatView 有 ShowToolTip，本端 UIBuffList 全文无 tooltip 调用。
- 修：UIBuffList::send_cursor 加 hover 命中（照 rightclick:389-396 的 slot=(31-w)/32），技能 buff 调 show_skill(Parent::SKILLBOOK, buffid, level,0,0)、道具 buff 调 show_item(-buffid)、离开 clear_tooltip；加 last_hover_buffid 成员。

### ⑤ 任务窗三态幽灵 qid（满屏未命名任务）
- 取证：服务端确实下发 started/completed（PacketCreator.java:580-607 + CharacterParser.cpp:215-237）；根因是当前端 UIQuestLog.cpp:629-646 缺 MinMS UIQuestLog.cpp:1129-1144 的 only_listed 过滤。
- 修：case1/case2 填充 ids 时加 `QuestData::get(qid) && has_real_name()` 过滤，幽灵 qid（infoNumber 孪生/无 QuestInfo）不再列出。
- "暂无任务说明"= live WZ QuestInfo.img/<id> 缺 name/描述（QuestData.cpp:144/193），非 UI 代码错，未动。

### ⑥ 商店 16 项（按钮/弹窗/金币/tab/i18n）
- 按钮跑左上角（确证）：UIShop.cpp:67-69 三主按钮 + :110/:118 tab 无 position → 补 Angel 1x 坐标 BtBuy(142,35)/BtSell(372,35)/BtExit(142,15)，tab(8,94)/(236+27i,94)。
- 确认/取消错位（确证）：UINotice.cpp:245-246 OK左/CANCEL右，与 UIEnterString:422-423 原生（确定右/取消左）相反 → 交换。
- 数量不在白框内：Textfield 绝对 bounds 陷阱（同怪物手册）→ draw(Point(0,0))、update(position+offset,dim)、send_cursor(绝对坐标)。
- SellItem 无金币图标（确证）：构造收 cur 却丢弃、无 currency 成员 → h 加 currency、构造存 cur、draw 画 (72,25)。
- 金币不在框内/溢出（确证）：mesolabel y=51 vs Angel DrawMoney@0x755e72 的 y=64 → 改 (447,64)；BuyItem 加名称截断（对齐 SellItem，防叠字）。
- tab 无底图：repurchaseInfo 是说明文字框被误当 tab 底图 → 移除误用，改中性 ColorBox 底条 + 文字激活态。
- 英文弹窗 5 处（确证）：UIShop.cpp:871/884/996/1096/1115 硬编码 → Locale::text("shop.*")，zh-CN/en-US 加键。
- 滚动条偏右（确证）：slider x=226/456、range(123,484) → 对齐 Angel 1x x=210/441、range(127,321)。
- 图标无灰格/左栏方块乱码/价格叠字像素级：源码无单独格子绘制、字体链已排除全局乱码（GraphicsGL.cpp:342/514）——需真机逐像素确认，未臆改。

### 手册（前一轮遗留一并收口）
- 搜索框坐标错（Textfield 绝对 bounds 陷阱）+ 标签褐色阴影（IRISHCOFFEE ColorBox）已修+编译；卡片语义（真图标/数字/满5奖牌/点击联动）未做——需用户确认是否继续（属较大改动）。

## 未改/待用户拍板项（诚实）

### ③ 退出确认提示"内容缺失" —— 已按用户拍板恢复WZ位图（见追加修复）
- 唯一残留：live text/53 是英文位图，用户参考端中文"一定要出吗？"需单独导入中文帧（未做，需用户提供/授权跨端转key）。若真机显示英文不满意，可选改回 locale 中文。

### ⑤ 任务窗右下按钮"垂直居中"
- 取证：当前代码 BAND_MID=378、:1103 top=BAND_MID-半高，与原生 v83 底带实测（coords.md §6，y367-391、钮高17、y370）逐像素吻合——已按原生底带居中。
- 用户诉求"整块灰蓝背景垂直居中"与原生行为不符。要改需拍板 A（底带色区，保持原生）vs B（整块背景居中，偏离原生）。未擅改。

### ④ 卡片拾取自动使用成 buff（服务端）
- 取证：怪物卡 238xxxx 本身不带 consumeOnPickup（02382020.img.xml 只有 info），不施 buff；Character.java:2127 applyTo 在 monster_card_auto_use 开关判定前是语义错位 bug，但真凶是"另一个带标记的消耗品"。DB game_config.monster_card_auto_use=false。需真机确认具体哪个道具触发，未擅改服务端。

### ④ 临时属性 UI
- 取证：源码已修（UI.cpp:585-592 移除 D 兜底、UIBuffList.cpp:437-443 删 D→makeactive、UIStateGame.cpp:110-112 建窗即 deactivate）。真机复现=live exe 旧版本。本轮已重新部署 dcbe7135，真机重开后应不再弹。

## 真机复验清单
1. 宠物：带速度属性宠物移动恢复全速（非45%慢速）。
2. 技能tooltip：等级文字在白线下、底部有留白、描述不溢出。
3. buff 图标：鼠标移入出 tooltip、移出清除。
4. 任务窗：进行中/完成不再满屏"未命名任务"（幽灵qid过滤）。
5. 商店：按钮在正确位置（非左上角）、确认/取消左右正确、数量在白框内、金币在框内、右栏价格有金币图标、弹窗中文、滚动条位置。
6. 退出确认/任务按钮居中：待用户拍板后再验。
7. 手册卡片语义：待用户确认是否继续。

## 诚实边界
全部 IDA/源码/WZ 静态证据 + 编译 + 部署，**未真机点测**。需拍板项（退出文案、任务按钮锚点、手册卡片语义、服务端卡片buff）未臆改。
