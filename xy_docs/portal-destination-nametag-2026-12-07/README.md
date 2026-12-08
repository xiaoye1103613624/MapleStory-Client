# 传送门目的地地图名牌 — 最终实现（2026-12-07）

## 需求
传送门下方增加"要去的地图名"，样式同角色名片：一层半透明深色底板 + 黄字。

## 实现
- `Gameplay/MapleMap/Portal.h`
  - include `Graphics/Text.h`；新增成员 `Text dest_label`。
  - 新增 `static bool is_explicit_visible(Type)`：REGULAR / TOUCH / WARP / SCRIPTED / SCRIPTED_TOUCH 为显式可见门。
- `Gameplay/MapleMap/Portal.cpp`
  - 构造期：仅 `is_explicit_visible && warpinfo.valid && !intramap && tid>0` 时，用 `NxHelper::Map::get_map_info_by_id(tid).name`（`String/Map.img/<cat>/<tm>/mapName`）一次性构造 `dest_label`（A11M / CENTER / YELLOW / NAMETAG）；空名留空不画。
  - `draw()`：门动画后 `if(!dest_label.empty()) dest_label.draw(position+viewpos+(0,26))`。
  - `PORTAL_LABEL_DY=26`：门 bounds 下沿 +25（`Portal.cpp:110-115`）再下移 1px。

## 证据链（行号）
- `Portal.cpp:22-53` 构造收 `tomap/tname`；`:78-93→100-119 draw`；`:110-115 bounds`。
- `MapPortals.cpp:52-53` 装饰门过滤；`:64-68/:155` 显式门集合。
- `Util/Misc.cpp:161-172` `get_map_info_by_id`→`mapName`；`:332+` `get_map_category`。
- `FieldMarker.cpp:19`、`Npc.cpp:177-178` 黄字 NAMETAG 同款；`GraphicsGL.cpp:1850-1929` NAMETAG 黑 0.6 底板。

## 决策
- 显示范围：仅显式可见门（用户拍板）。
- 显示时机：常驻（用户拍板）。

## 验证
- 编译：✅ Release/x64/v142 通过，`error C`=0，产出 `MapleStory.exe`（隔离目录 `build-portal-nametag-20261207`）。
- 真机：❌ 未部署、未发包点测——见 `测试文档.md`，验收前不宣称已上线。

## 回滚
还原 `Portal.h` / `Portal.cpp` 两文件；无 WZ/IMG/配置改动，无需转 key。
