# 怪物手册按原生 v83 补齐（2026-12-01）

承接 `monsterbook-full-audit`。用户纠正：原生v83怪物手册是完整的，"IDA具名方法/字符串0命中=原生无此功能"是方法论错误。本轮用 IDA 反汇编（Angel.i64 @13337）+ MinMS 源码 + 高版本资源三路取证，翻案并补齐。

## 零、方法论翻案（关键）
上次判"原生无搜索"依据"具名方法无Search handler + 字符串find_regex 0命中"——**错误**。IDA实证：handler 是数据驱动注册的（`sub_862009` 指针登记在 `0xb3a054`），搜索框是控件2005（CCtrlEdit @0x8629cc），中文串是 UTF-16 未识别为 string。符号/字符串检索必然漏判。高版本取证也翻案IV：这套拆分img用GMS `TSPHKw==`（非全零），且083与高版本怪物手册UI 15节点+PNG字节级完全相同、String 344条同构——**高版本对083零增量，以083为主**。

## 一、IDA 铁证（Angel.i64 @13337）
| 功能 | 地址/调用链 | 结论 |
|---|---|---|
| 搜索 | 控件2005=CCtrlEdit(49,30,120x15)@0x8629cc；BtSearch id2000→sub_862009@0x862018→GetText@0x862081→sub_867ABD@0x867ABD→GetCard@0x686368 哈希精确匹配；回车@0x862120同链 | **存在，精确匹配** |
| 未收集卡 | LoadBookIcon@0x685857 全量加载Icon；LoadCard@0x6848a6 遍历全部238xxxx建卡；取卡@0x684E95 空卡返`*(a2+4)=0` | **全量+未收集占位** |
| 右侧信息 | LoadMobInfo@0x866c2c：GetMapString@0x8672af(地图名)、GetItemSlot@0x86746b(道具)非裸id；Mob/07D.img 立绘 | **名字非id** |
| episode | MinMS/MonsterBook.img 有 episode 文本 | 故事页 |
| 左标签 | UpdateCheckList@0x867be6：9分类，category9=总览 | 分类筛选 |

## 二、已补齐（客户端 SHA `b69e5f86` 已部署 live+回滚源+build 三处统一）
1. **搜索框**：UIMonsterBook.h 加 `Textfield search_field`（原生控件2005）；cpp 构造/draw/update/send_cursor/send_key 接线；`do_search()` 按怪名精确匹配（IDA 0x686368）+ 子串兜底；BtSearch(:605 空实现)与回车(Enter)都触发；复用现有 locale `monsterbook.found/not_found`。
2. **全量卡片含未收集灰显**：`CardEntry` 扩 `{id,level,mob_id,owned}`；`load_cards()` 读 `Item/Consume/0238.img` 全部238xxxx建目录（mob_id=info/mob），owned=玩家已收集；draw 未收集半透明(0.35)灰显；满级角标只 owned 画；初始选中首张已收集；统计(total/special)、便签亮都只算 owned。
3. **右侧信息名字**：tab1 map id→`NxHelper::Map::get_map_info_by_id().name`；tab2 reward itemid→`ItemData::get().get_name()`；兜底 id。
4. **episode 故事页**：tab0 选中卡时显示 `MonsterBook.img/<mob>/episode` 文本；点tab0 不再清选中（保留以显示故事）。

## 三、未改（诚实）
- **右页底常驻 fullMark**：IDA 说 fullMark 是"集满纪念印章"UI贴图，未见全图鉴完成判定/奖励；当前端右页底无条件画(:585)是疑点，但原生是否"集满才画"未实证，本次保留原样不臆改。
- **HP/MP 恒???**：IDA 未定论具体槽位，MinMS/当前端都恒???，保持一致。
- **全图鉴完成奖励**：服务端无此逻辑（grep 无命中），属新功能，未做。

## 四、编译/部署/验证
- 客户端 build EXITCODE=0，SHA `b69e5f86`，三处统一。
- 服务端本轮无改动。
- **真机未验**：未发包/点测/截图。重验前核对 live SHA=b69e5f86。

## 五、真机复验清单
1. 搜索框输入怪名→回车或点搜索→跳到该卡（精确匹配）
2. 未收集卡灰显、已收集正常、满级有 fullMark 角标
3. tab1 出地图名、tab2 出道具名（非数字）
4. tab0 选中卡出怪异故事 episode
5. 左9分类筛选、右键设封面、HP/MP ??? 不受影响
