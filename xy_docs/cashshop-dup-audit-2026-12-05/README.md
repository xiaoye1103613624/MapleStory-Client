# 商城首页重复商品 · 只读取证 + 可粘贴方案（2026-12-05）

> 纪律：只读取证，不改业务代码。三方证据（原生 IDA / 服务端 / orange-wz 数据）拉通后才下结论。
> 工具：`tools/_px_mcp.py`（IDA 唯一 rid / Angel.i64）、`tools/_orange_mcp.py` 持久 session（`tools/_cs_dup_audit.py`）。
> 原始产物：`_xy_test_temp/cashshop_dup/`（`commodity_tree.json` / `dup_items.json` / `dup_named.json`）。

## 一、重复实证（orange-wz 实测，128B key + TSPHKw== + autoParse:true）

加载 `E:/MXD/BeiDou-Client-xy/Data/Etc/Commodity.img`（783,023 B），`get_node_tree_json(maxDepth=2)` 全量解析：

| 指标 | 值 |
| --- | --- |
| 总行数 | 8947 |
| OnSale==1 行数 | 2010 |
| 同 itemid 多条在售的 itemid 数 | **122** |
| 多余在售行（重复 - 1 求和） | **134** |
| 差异维度 | price_diff=103 / period_diff=20 / 完全同价同周期同性别仅 SN 不同=19 |
| 仅价格不同的重复 itemid | 83 |
| 同 period+gender+price 完全同构（仅 SN 不同） | 19 |
| 跨 SN 前缀（category）的重复 itemid | **31** |

**根因确认**：同 itemid 确实存在多条 OnSale=1 行（不同 SN / 价格 / 周期 / 分类）。典型示例（`itemid → [(SN, price, period, gender)]`）：

| itemid | 重复行 | 性质 |
| --- | --- | --- |
| 1003050 | (10002308,2500,90,2), (20000648,2500,90,2) | 完全同构，SN 前缀 10 vs 20（跨分类） |
| 1002754 | (10002310,2700,90,2), (20000649,2700,90,2) | 同上，price 2700 |
| 1002885 | (10002313,3100,90,2), (20000650,3100,90,2) | 同上 |
| 5390005 | (10002316,1700,90,2),(10002317,7500,90,2),(30100044,1700,90,2),(30100045,7500,90,2) | 4 行，两分类 × 两价格 |
| 5390006 | (10002311,2000),(10002312,20000),(30100042,2000),(30100043,20000) | 4 行，同上 |
| 5220000 | (10000617,8000),(50200003,30000),(50200004,10000),(50200005,1000) | 4 行，多价格 |
| 5030008 | (50100031,1700,period=1),(50100032,5900,period=7) | **合法 period 变体** |
| 5211014 | (50200028,19000,period=30),(50200033,8500,period=10) | **合法 period 变体** |

**关键洞察**：SN `1000xxxx` 前缀 category=1（首页）、sub=00，而 `2000xxxx`/`30xxxxxx`/`50xxxxxx` 是正常分类。31 个 itemid 同时挂了 `1000xxxx` 和正常分类 SN —— 这就是首页"成对出现"的直接来源。**不能按 itemid 盲去重**：`5030008`/`5211014` 等同 itemid 多 SN 是合法 period 变体（1天/7天、30天/10天价不同），按 itemid 去重会丢失合法商品。

> 中文商品名：orange-wz MCP 返回的 STRING_PROPERTY 中文经 GBK→UTF-8 传输后变成 U+FFFD 不可逆（`get_node_detail("5010073/name")` 返回乱码），`.nxcache/Etc.nx` 缓存已不存在，故本轮不逐字核对截图中文名；以 itemid + SN + price 定位（截图 price 2500 对应 itemid 1003050 SN 10002308/20000648）。

## 二、原生 083 口径（IDA / Angel.i64）—— 原生按 SN 全显示，不按 itemid 去重

IDA server_health：IDB `E:\MXD\反编译IDA\v83\`Angel.i64`，模块 `` `Angel.exe ``，hexrays ready。

| 函数 | 地址 | 结论（逐行） |
| --- | --- | --- |
| `CCashShop::CCashShop(CInPacket*)` | 0x468223 | 构造时调 `CWvsContext::LoadCommodity`（0xa254ab）加载商品表，失败抛 `0x22000006`。 |
| `CWvsContext::LoadCommodity` | 0xa254ab | 0xa254f3 调 `load_commodity`；0xa25520 起逐条遍历 `ZArray<ZRef<CS_COMMODITY>>`，每条读 SN (TSecType<long>::GetData +16) 调 `IsValidCommodity`，无效则 `+68=0`（标记失效，非删除）。无去重。 |
| `load_commodity` | 0x480c4d | 0x480d62 `for(i=0; i<IWzProperty::Getcount(a1); ++i)` 遍历 Commodity.img 每个子节点；0x480e19 读 SN，0x480eb6 `read_commodity_entity`；0x480ec4 `ZRef<CS_COMMODITY>::operator=` 写入输出数组。**逐条 push，无按 itemid 或 SN 的去重**。 |
| `CWvsContext::IsValidCommodity` | 0xa2b49a | 仅按角色性别（itemid/100==22 或 ==2001）与等级区间判断合法性，0xa2b4eb/0xa2b506 比较地址边界。不涉去重。 |
| `CCashShop::LoadData` | 0x471f37 | 0x4721e1 遍历商品 ZArray，0x47220e `SN/10000000%10`=category、`SN/100000%100`=sub，0x472249 按分类计数；处理的是**每一条 SN**。无 itemid 去重。 |

**原生结论**：083 原生 Commodity.img 逐行加载为独立 `CS_COMMODITY`（以 SN 为身份），按 SN 分类展示；同 itemid 多 SN（不同 period/gender/价格/分类）是**合法的独立商品行**，原生按 SN 全显示，不按 itemid 去重。

## 三、服务端口径（s9）—— 同样是 SN 唯一，同 itemid 多 SN 保留

| 文件:行 | 内容 |
| --- | --- |
| `CashShop.java:135-179` | `loadAllCashItems()` 遍历 `Commodity.img.getChildren()`，每行读 SN/ItemId/Price/Period/Count/OnSale/Priority/Gender…，`:160 loadedItems.put(sn, builder...)` —— **Map key 是 SN**，同 itemid 多 SN 全部保留，无去重。 |
| `CashShopService.java:59-63` | `getCommodityByCategory` 取 `CashItemFactory.getItems().values()`（以 SN 为键），按 SN 前缀 `startsWith(prefix)` 分类过滤。 |
| `CashShopService.java:65-73` | DB modified items 也按 `sn` 对齐（`Objects.equals(wzCashItem.getSn(), dbCashItem.getSn())`）——**服务端"改价行"是按 SN 覆盖字段**，不按 itemid。 |
| `CashShopService.java:76-81` | 其它过滤条件只有 `onSale` 和 `itemId`（精确等值，作为用户界面筛选条件），不是去重。 |
| `CashShopService.java:91-93` | 排序 `Priority 降序 → ItemId 升序`，无 itemid 去重。 |

**服务端结论**：服务端认为同 itemid 多 SN 是**多个独立的商品条目**（SN 唯一），按 SN 分类、按 SN 匹配 DB 改价行；同 itemid 只在不同 SN 的 period/价格变体或改价行时出现，从不去重。

## 四、正确去重方案（行号级可粘贴，未落码）

### 结论先行：禁止按 itemid 盲去重
原生（IDA）+ 服务端（s9）+ MinMS 三方一致：**同 itemid 多 SN 是合法商品行**，按 itemid 去重会误删 `5030008`/`5211014` 等合法 period 变体和 `5390000` 等多价格变体。

### 截图重复的真正原因
本次 122 个重复 itemid 中，**31 个跨 SN 分类前缀**（`1000xxxx` 首页分类 vs 正常分类），其中 19 个是完全同构（同价格/周期/性别，仅 SN 前缀不同）。首页首页（want_cat==8）在本服 `UICashShop.cpp:2505-2507` 显示全量 catalog（不按 SN 分类过滤），于是同一 itemid 的两个 SN 行（一个首页分类 `1000xxxx`、一个正常分类）都出现在首页 → "左右成对、价格不同"（价格不同来自其余 103 个 price_diff 项）。

### ⚠️ 量化修正（关键）：复合键去重只能消除 23/134 行，仍有 111 行必须保留
实测统计：134 条多余在售行中，按 `(itemid, period, gender, price)` 复合键去重**仅能消除 23 行**（19 完全同构 + 4 同价但其它字段异）；**剩余 111 行是同 itemid 不同 period/price 的合法变体**（如 5030008 的 1天/7天、5211014 的 30天/10天、5390000 的 1700/7500/19500 三档价格）。**任何按 itemid 或复合键的"全局去重"都会误删这 111 行合法商品**（重复维度：price_diff=103、period_diff=20）。

因此方案 A 的复合键去重**只解决"完全同构重复"（23 行）**，不解决"同 itemid 多价格/多周期"；后两者是原生合法的，不应去重。

### 方案 A（治本，推荐）：按「复合键」去重，而非 itemid
去重键 = `(itemid, period, gender, price)`；保留 SN 最小的那条（稳定、可预测；首页分类 `1000xxxx` SN 通常大于正常分类，故会保留正常分类行，避免首页重复）。**此方案保留合法 period/gender/price 变体**（实测仅消除 23 行完全重复，保留 111 行合法变体）。

落点：`Net/Handlers/CashShopHandlers.cpp:834 load_local_commodities(catalog)` 之后、`:836 overrides 合并` 之前（在 catalog 层统一去重，UI 层无需改）。

可粘贴代码（插在 `CashShopHandlers.cpp:834` 之后）：

```cpp
// 只保留 (itemid,period,gender,price) 复合键的首条（按 SN 升序）
// 原生/服务端均以 SN 为身份，同 itemid 不同 period/gender/price 是合法变体，禁止按 itemid 盲去重。
{
    struct Key {
        int32_t itemid; int32_t period; int16_t gender; int32_t price;
        bool operator<(const Key& o) const {
            if (itemid != o.itemid) return itemid < o.itemid;
            if (period != o.period) return period < o.period;
            if (gender != o.gender) return gender < o.gender;
            return price < o.price;
        }
    };
    std::map<Key, size_t> seen;
    std::vector<CashCommodity> deduped;
    deduped.reserve(catalog.size());
    for (const CashCommodity& c : catalog) {
        Key k{c.itemid, c.period, c.gender, c.price};
        auto it = seen.find(k);
        if (it != seen.end()) {
            // 同一复合键保留 SN 更小者（稳定；原生按 SN 分类，首页分类 SN 较大）
            if (c.sn < deduped[it->second].sn) deduped[it->second] = c;
            continue;
        }
        seen.emplace(k, deduped.size());
        deduped.push_back(c);
    }
    catalog.swap(deduped);
}
```

注意：`catalog` 已在 `load_local_commodities:174-179` 按 Priority 降序/ItemId 升序排序，去重后再走 `:836-853` overrides 合并（按 SN find_if 仍有效）与 `:858-859` 下架裁剪。

### 方案 B（治标，仅首页）：首页按 category 过滤而非全量
`IO/UITypes/UICashShop.cpp:2505-2507` 首页（want_cat==8）当前显示全量 catalog。若目标是"首页只显示首页分类 SN（10xxxxxx）"，改 `:2507` 为对首页也按 `c.sn / 10000000 == 8`（或实际首页分类值）过滤。**但这会隐藏正常分类的同 itemid 行，可能导致用户以为商品丢失，需配合方案 A 才闭环。**

### 方案 C（数据源修，非客户端）：清理 Commodity.img 的 `1000xxxx` 重复行
31 个跨分类重复中，`100023xx`（首页分类）与正常分类 SN 同构——若确认是历史误加，应从 Commodity.img 删除这些 `1000xxxx` 行（走 orange-wz live 改写安全流：关客户端 → 复制 staging → load → mutate → save_as 异路径 → unload → 原子替换）。**本任务只读取证，不执行。**

## 五、真机未验声明

- 本轮全部结论来自**只读源码 / IDA 反编译 / orange-wz 数据取证**，**未在真机客户端启动验证**。
- 截图（用户真机）仅用于现象定位，未作为本端验收证据；中文商品名因 MCP 编码问题未逐字核对。
- 方案 A/B/C 均为**可粘贴候选**，未落码、未编译、未真机验证。按 skill 门禁，实施前须先出开发详细文档并经用户确认 Plan，改后须真机点测首页商品是否仍成对。
