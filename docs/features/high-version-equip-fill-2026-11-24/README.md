# 高版本装备补齐与 !item 加固（2026-11-24）

## 结论（先说结果）

- **本地全源搜索**：指定 5 个目录（BeiDou_S9 / 20dalu / 192整合版 / MapleRoot Full Repack / 095PLUS2）+ live xy、服务端 wz —— 金丹戒指 1113325-30 等 21 个戒指**任何本地源都没有美术**；图鉴站（dvg 全 dataset）同样 404。按用户裁决「没有就不补」，这批**跳过**。
- **修正后的真实缺口**（全树扫描，非目录猜测）：服务端 32637 个有名装备中，live 客户端缺 3008 个角色图；其中批准高版本前缀 115/118/119/120/166/167 **只缺 1 个**（1182259，图鉴站也无图 → 跳过），戒指 111xxxx 缺 210 个。
- **图鉴站补齐**：210 个缺口戒指中 **189 个**在 `mxd.dvg.cn/dbsource/icon/item/<id>.png` 有图标 → **已全部补齐**；其余 21 个（含金丹系列）无源 → 跳过。
- **加固**：服务端 `!item` 增加角色美术门禁，无 art 拒绝发放（编译 EXIT=0）。
- **真机验收**：未做。`nxcache` 会在下次客户端启动按 mtime 自动重建（new .img 23:46 > Character.nx 11-21），逻辑见 `Util/ImgFiles.cpp:255-303`。

## 逐项证据与代码行号

### 1. 缺口定位（全树扫描，避免上轮目录猜测错误）
- 基准：`E:/project/BeiDou-Server_s9/gms-server/wz-zh-CN/String.wz/Eqp.img.xml`（32637 个有名装备 id）。
- 客户端：递归扫描 `E:/MXD/BeiDou-Client-xy/Data/Character/**` 所有 `.img`，按 `0<id>.img` 匹配，不猜分类目录。
- 结果：缺 3008；HV 6 前缀缺 1（1182259）；ring 111xxxx 缺 210。
- 图鉴站覆盖：`https://mxd.dvg.cn/dbsource/icon/item/<id>.png` 逐个 HEAD → 189 个 200、21 个 404。
- 21 个无源 id：1113308/1113314/1113315/1113317/1113318/1113325/1113326/1113327/1113328/1113330/1115325/1112880-1112889。本地 5 个目录 + 服务端 wz 全查无果。

### 2. 补齐流水线（orange-wz，AGENTS §3 安全流）
每个 id：
1. `create_img_file(fileName=0<id>.img, key={GMS, iv=TSPHKw==, userKey=128B DEFAULT_KEY})`
2. `create_child_node(info, type=LIST)`
3. `create_child_node(info/icon, type=CANVAS, base64Png=图鉴站PNG, pngFormat=ARGB4444)`
4. `create_child_node(info/islot, type=STRING, value=Ri)`
5. `save_as` 到 staging（异路径）→ 抽样 `load_files` 复核 `info/icon=CANVAS_PROPERTY`
6. 原子复制进 live：`E:/MXD/BeiDou-Client-xy/Data/Character/Ring/`（2214 → 2403，无覆盖）

### 3. 服务端同步（让加固门禁放行）
- 为每个 id 生成最小 `wz/Character.wz/Ring/0<id>.img.xml`（info/icon canvas + islot/vslot=Ri；服务端 `XMLDomMapleData.java:168` 对 canvas 只取 width/height，不需要像素）。
- 189/189 XML 通过 `ET.parse` 校验；服务端 Ring XML 2214 → 2403。
- 门禁决策实测：1112997 有 name + 新 XML → ALLOW；1113325 有 name 但无 XML → REJECT（预期）。

### 4. 加固代码（已编译）
- `ItemInformationProvider.java:356` 新增 `hasEquipArt(int)`：复用 `getItemData()`（itemData+equipData 两路）。
- `ItemCommand.java:90-94`：装备类发放前 `if (isEquip && !ii.hasEquipArt(itemId))` → `dropMessage(5, message8)` 并 return；:104 复用 `isEquip` 布尔。
- `message_zh_CN.properties:301` / `message_en_US.properties:303` 新增 message8 提示。
- `mvn -o -q -DskipTests compile` EXIT=0（JDK21）。

## 跳过项（用户裁决：没有就不补）
- 金丹戒指 1113325/26/27/28/30 等 21 个戒指：所有本地端 + 图鉴站均无图标/资源。
- 1182259（唯一 HV 缺口）：图鉴站无图。
- 这 22 个 id 仍会在服务端 String 中有名字，但被新门禁拦截，不会生成无图标坏装备。

## 验收声明
- ✅ orange-wz 读回 3 个抽样 live img：icon=CANVAS_PROPERTY。
- ✅ 189 个 XML 全部合法；编译通过。
- ⚠️ nxcache 未手动重建；下次客户端启动自动重建（mtime 已满足），未在当前运行进程验证。
- ⚠️ 服务端未重启（改后 class 未热加载）；真机 `!item` 发包未验收。
- ⚠️ 图鉴站图标是高版本 CMS 画风，与 v083 原生图标混用可能风格不一（用户已知悉并同意补）。

## 产物
- 下载图标：`_tmp_owz/icons/`（189 PNG）；staging imgs：`_tmp_owz/stage_out/`（189 img）；server XML：`_tmp_owz/xml_out/`（189 xml）。
- 脚本：`_tmp_owz/batch_build.py`、`gen_xml.py`、`accurate_gap.py`。
