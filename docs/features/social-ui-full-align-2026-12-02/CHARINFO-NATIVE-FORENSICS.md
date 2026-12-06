# 个人情报（UICharInfo）083 原生逐控件只读取证 + 详细改法（2026-12-02）

> 全程只读取证，未改任何代码/资源。IDA @ `E:\MXD\反编译IDA\v83\`Angel.i64`（`server_health` 确认 module ``Angel.exe`` / imagebase 0x400000 / hexrays_ready=true）；
> orange-wz @ 10012，128B DEFAULT_KEY + GMS IV `TSPHKw==`，`autoParse:true`，`exclusive:false`，load→query→unload_all；
> **真机未验**。证据落盘 `tools/_charinfo_probe/`（含 `*.fmt.txt` 行号化反编译）。

## 0. 一句话结论（顶层设计）

缺口清单（DEEP-AUDIT-RESULT.md §二）把两类东西混为一谈，必须拆开：

| 类别 | 控件 | 083 原生是否真用 | 依据 |
|---|---|---|---|
| A 真功能（原生引用+绘制） | bossPetCrown(SP_4682)、ReqLv(SP_2564)、Marry(SP_2577/2578)、BtPetHide/Show(2566/2567)、BtTamingHide/Show(2568/2569)、BtCollectionHide/Show(5181/5182)、BtExceptionShow(2579)、BtPetD(4681) | ✅ 真用 | 反编译 SP_ 引用全集 + Draw/OnCreate 证据 |
| B 残留节点（WZ 有、原生零引用） | BtPresent/BtMeso/BtRegister/BtDelete/BtSearch/BtBookHide/BtBookShow/BtExceptionHide | ❌ 原生不创建/不绘制/不发包 | 反编译 `SP_*USERINFO*` 全集无此项；OnButtonClicked 分派表无对应 ID；字符串表唯一命中在 MonsterBook/GuildBoard/NewYearsCard |

**关键翻案**：WZ 里这些节点**全部存在**（orange-wz autoParse:true 实证），但"节点存在"≠"083 原生使用"。这与 DEVELOPMENT-PLAN.md:74 的家族5tab翻案（"IMG 残留节点原生不创建"）是同一范式。B 类**不建议补**——补了等于制造 083 原生没有的按钮，属"照搬高版本/想象开发"，违反 xiaoye-maple-story-dev 门禁。

---

## 1. 原生逐控件反编译（Angel 地址级）

### 1.1 OnButtonClicked@0x8FF5B0（符号真起点，size 0x200）——button ID→handler 全表
反编译证据 `OnButtonClicked_8FF5B0.fmt.txt`：

| ID | 地址 | 行为 |
|---|---|---|
| 1000 | 0x8ff5ed→0x8ff66d | `CWvsContext::UI_Close(...,10)` 关闭 |
| 2000 | 0x8ff5f1→0x8ff655 | `sub_900BD9(this,1)` 子窗 toggle |
| 2001 | 0x8ff5f4→0x8ff648 | `sub_900BD9(this,2)` 子窗 toggle |
| 2002 | 0x8ff5f7→0x8ff637 | `CField::SendJoinPartyMsg` 组队申请 |
| 2003 | 0x8ff5de→0x8ff694 | `CField::SendInviteTradingRoomMsg` 交易邀请 |
| 2004/2005 | 0x8ff6a6/0x8ff6a9→0x8ff6b9 | `SendGivePopularityRequest` 人气 ±（bInc=1/0） |
| 2007 | 0x8ff5cd→0x8ff6da | `sub_9009BF` 收起 |
| 2008 | →0x8ff762 | `SetState(2)` |
| 2009/2011 | →LABEL_29 | `SetState(0)` |
| 2010 | →0x8ff766 | `SetState(3)` |
| 2012 | 0x8ff76c | `sub_9009BF` |
| 2013/2014/2015 | 0x8ff778 | `*(this+1668)=a2-2013` 宠物 tab 切换 |
| 2016 | 0x8ff6fc→0x8ff745 | 家族：`UI_Toggle(27)` / `UI_Open(28)` |
| 其它 | 0x8ff7a2 | 交给 `CUIWnd::OnButtonClicked` |

**结论：分派表里没有礼物/金钱/注册/删除/搜索/手册按钮的任何 ID。** B 类控件即使 WZ 有贴图，也没有对应点击逻辑。

### 1.2 OnCreate@0x8FECB1（符号真起点，size 0x616）——到底创建什么
证据 `OnCreate_8FECB1.fmt.txt`：
- L12 `StringPool::GetBSTR(..., SP_4682_UI_UIWINDOWIMG_USERINFO_BOSSPETCROWN)` → L25 `IWzGr2D::CreateLayer` 建皇冠 layer，挂在 `this+1780`；L38 `IWzGr2DLayer::Animate` 播放动画。
- L65 `CUIWnd::OnCreate(a2, v52[0])`（UOL = `word_AF0E08`，指向控件布局表）创建窗口基础按钮；随后仅在 `*(this+361)&3 == 1/2` 时按需建 `CUIUserInfoDetail`（勋章Detail）或 `CUIUserInfoWishList`（心愿单）子窗。
- **没有** Present/Meso/Register/Delete/Search/Book 的 GetBSTR/GetObjectA/CreateLayer 调用。

### 1.3 Draw@0x901185（size 0x25C2，2148 行）——绘制与坐标
证据 `Draw_901185.fmt.txt`：

| 控件 | 绘制点 | 触发条件 / 坐标 | 数据源（成员偏移） |
|---|---|---|---|
| Marry 结婚图标 | fmt L1043 `v317 = *(v2+416)==0`；L1056 `SP_2578_..._MARRY_UNMARRIED_0`；L1083 `SP_2577_..._MARRY_MARRIED_0` | 未结婚→UNMARRIED，已婚→MARRIED；WZ canvas 20×17（Marry/married/0、unmarried/0 实测） | `*(v2+416)` 布尔态 |
| ReqLv 需求等级标签 | fmt L598 `SP_2564_..._REQLV`（@0x901682）、L1661 同 SP（@0x9020ab） | L644 `nTop=306`、L656 `nLeft=52-(文字宽>>1)` 水平居中；文本 = `SP_1887_REQLEVEL` + `get_int32(Item,"reqlevel")` | 道具 `reqlevel` 字段 |
| bossPetCrown 皇冠 | OnCreate L12/L25/L38 建 layer+Animate | 动画层，随 `SetLayer` 显隐 | SP_4682 |
| Hide/Show 按钮 | SP_2566~2569 / 5181~5182 在反编译出现 | 按钮态随子窗 toggle；详见 SetState/SetLayer | — |

### 1.4 原生 UserInfo SP_ 引用全集（反编译文本 grep，`grep -rhoE 'SP_[0-9]+_.*USERINFO.*'`）
```
2051 BACKGRND / 2052 BACKGRND2 / 2055 BACKGRND5 / 2057 BACKGRND7
2564 REQLV / 2566 BTPETHIDE / 2567 BTPETSHOW / 2568 BTTAMINGHIDE
2569 BTTAMINGSHOW / 2572 BTITEM / 2573 BTWISH / 2574 BTFAMILY
2575 BTPARTY / 2576 BTTRADE / 2577 MARRY_MARRIED_0 / 2578 MARRY_UNMARRIED_0
2579 BTEXCEPTIONSHOW / 4681 BTPETD / 4682 BOSSPETCROWN
5181 BTCOLLECTIONHIDE / 5182 BTCOLLECTIONSHOW
```
- **BtPresent / BtMeso / BtRegister / BtDelete / BtSearch / BtBookHide / BtBookShow / BtExceptionHide 一个都不在。**
- 字符串表旁证（IDA `find_regex`）：`BtRegister` 唯一命中 `w.img/MonsterBook/ContextMenu/BtRegister`；`BtDelete` 唯一命中 `w.img/UserList/Guild/GuildBoard/BtDelete`；`BtSearch` 唯一命中 `w.img/NewYearsCard/BtSearch`。均与 UserInfo 无关。`BtPresent/BtMeso/BtBook/BtHide/BtShow/ReqLv/Marry/Crown` 零命中（走 StringPool 索引，不落字面量）。

---

## 2. orange-wz 节点实证（autoParse:true）

根：`E:/MXD/BeiDou-Client-xy/Data/UI/UIWindow.img`（`UiAssetResolve.cpp:52` 的 legacy `UIWindow.img/UserInfo`）。128B key + TSPHKw==，`load_files exclusive:false` 成功 `{loadedCount:1}`。

`list_children("UserInfo")` 实证存在的节点（原文落盘 `wz_userinfo_children.txt`）：
- backgrnd/backgrnd2..backgrnd7（CANVAS）
- **ReqLv**（CANVAS 31×10）、**bossPetCrown**（CANVAS 18×12）
- **Marry**（LIST）→ 子节点 `married`、`unmarried`，各含 `0`（CANVAS 20×17）
- **BtPresent / BtMeso / BtRegister / BtDelete / BtSearch / BtBookHide / BtBookShow / BtExceptionHide**（LIST）——存在但原生无引用
- BtPetHide/BtPetShow/BtTamingHide/BtTamingShow/BtCollectionHide/BtCollectionShow/BtExceptionShow/BtFamily/BtParty/BtItem/BtWish/BtTrade/BtPet1/2/3（LIST）

**A 类要绑的节点全部实证存在；B 类节点虽存在但原生不用。** 注意 WZ 节点名是小写 `bossPetCrown`（非 `BossPetCrown`）。

---

## 3. 当前端 UICharInfo 对应结构 + 行号级改法（只做能纯客户端还原的）

### 3.1 bossPetCrown 皇冠叠加（✅ 纯客户端可还原）
- 数据/资源：节点 `UserInfo/bossPetCrown` 18×12 CANVAS 已实证。
- 改法落点：`IO/UITypes/UICharInfo.cpp` 构造函数 L60-62 取 `UserInfo` 后，`L75 sprites.emplace_back(backgrnd)` 之后加 `Sprite crown = Sprite(UserInfo["bossPetCrown"])` 成员（在 `UICharInfo.h` 的 Main Window 区 L157-163 附近加 `Sprite boss_crown;`）；`draw()` L305 角色预览之后、L308 名字条之前，按宠物 tab 选中且在 PET 子窗展开时 `boss_crown.draw(position + <偏移>)`。
- **偏移需真机/截图校准**：原生用 layer+Animate（OnCreate L25/L38），伪码未给出静态像素坐标；不可臆造坐标硬编码。建议先以 `position + Point<int16_t>(63,129)`（角色预览锚点，L305）为基准，运行时截图对齐。

### 3.2 Marry 结婚图标（✅ 纯客户端可还原，数据已有）
- 数据已有：`Net/Handlers/PlayerInteractionHandlers.cpp:42` `bool married = recv.read_byte()!=0`；`:50` `data.married=married`；`:135` `update_extras(...,married)`。当前 `UICharInfo.cpp:904-909` 仅把 married 拼进小字 `charinfo.married`，未驱动图标。
- 资源：`UserInfo/Marry/married/0`、`unmarried/0` 各 20×17 CANVAS 实证。
- 改法落点：`UICharInfo.h` L157-163 加 `Sprite marry_icon` 成员（或 `BoolPair<Sprite>`）；构造函数 L60-62 后加载两态；`update_full()` L948 后根据 `data.married` 选定态；`draw()` L308 名字条绘制后叠加 marry_icon（原生 `*(v2+416)` 布尔驱动，fmt L1043）。
- 坐标：`SP_2577/2578` 在角色/名字子区域绘制，v318/v322 因 Hex-Rays 变量合并无法静态定像素——**标注为需截图校准**，不臆造。

### 3.3 ReqLv 需求等级标签（⚠️ 部分可还原，数据源待定）
- 原生逻辑：`SP_1887_REQLEVEL` + `get_int32(Item,"reqlevel")`（Draw fmt L969/983），画在 `nTop=306`、`nLeft=52-(宽>>1)`（fmt L644/656）。这是**装备 tooltip 的需求等级**，不是角色面板字段。
- 当前端：`CharInfoData` 无 reqlevel 字段；`UICharInfo.cpp` 道具子窗 L1127-1142 只画图标+名字。
- 可还原部分：若仅在 tooltip 叠 reqlevel，走 `ItemData`/tooltip 系统（非 UICharInfo），且需确认服务端 CHAR_INFO 装备项是否带 reqlevel——**当前协议无此字段**，标为"数据源待定/需服务端字段"，不臆造。

### 3.4 手册按钮（✅ 逻辑已有，按钮无原生依据）
- 当前端靠快捷键 O 开怪物手册（`draw()` 不画 BtBook）；原生 SP_ 全集无 BtBookHide/Show 引用，OnButtonClicked 无手册 ID。
- **结论：不改。** 逻辑已通过快捷键覆盖，补按钮属制造原生没有的控件。若用户坚持要"手册按钮外观"，需先与用户确认是否接受偏离 083 原生（决策点，不擅自做）。

### 3.5 宠物 equipItemid 渲染（✅ 纯客户端可还原，数据已有）
- 数据已有：`PlayerInteractionHandlers.cpp:64` `pet.equipItemid = recv.available()>=4 ? recv.read_int():0`，写入 `CharInfoData::Pet::equipItemid`（`UICharInfo.h:42`）。
- 未渲染证据：`UICharInfo.cpp:1053-1080` `draw_pet_panel()` 只画名字(L1064)/等级亲密度饱腹(L1065)/宠物本体 icon(L1066-1072)，**从未使用 `full_data.pets[i].equipItemid`**。
- 改法落点：`draw_pet_panel()` L1072 之后，加 `const ItemData& eq = ItemData::get(full_data.pets[i].equipItemid); if(eq){ Texture eicon = eq.get_icon(false); eicon.draw(DrawArgument(position + <宠物装备槽偏移>)); }`。
- 偏移：宠物装备槽在 backgrnd2(275×399) 内，参考本体 icon 位 `(40,210)`（L1071），装备槽建议 `(40,250)` 起——**需截图校准**，标注不臆造。

---

## 4. 不可客户端还原（需服务端数据/协议，明确列出，不臆造）

| 缺口 | 缺什么 | 证据 |
|---|---|---|
| BtPresent 礼物发包 | 083 原生无 button ID、无 handler、SP_ 无引用；服务端 `CashOperationHandler` 有 wishlist 但非此按钮 | OnButtonClicked 全表 + SP_ 全集 |
| BtMeso 金钱交易 | 同上，原生无引用 | 同上 |
| BtRegister/BtDelete/BtSearch 注册/删除/搜索 | 同上；字符串唯一命中在 MonsterBook/GuildBoard/NewYearsCard，非 UserInfo | IDA find_regex + SP_ 全集 |
| BtBookHide/Show | 原生无引用；手册靠快捷键 O | SP_ 全集 + 当前端 send_key |
| BtExceptionHide | WZ 有节点但原生 SP_ 只有 BtExceptionShow(2579) | SP_ 全集 |
| ReqLv 字段 | 当前 CHAR_INFO 协议无 reqlevel；需服务端在装备项补字段 | PlayerInteractionHandlers.cpp:32-64 无 reqlevel 读取 |
| 皇冠/Marry 精确像素坐标 | 原生用 layer+Animate / 变量合并伪码，静态拿不到常量 | OnCreate L25/L38、Draw fmt v318/v322 |

---

## 5. 交付口径（不越权）

- 已做：IDA 逐函数反编译（地址级）+ orange-wz autoParse:true 节点实证 + 当前端源码行号比对。
- 未做：不改代码/资源、不编译、不部署、不真机点测。
- 建议下一步（交用户/lead 拍板）：① A 类 3.1/3.2/3.5 三项纯客户端改法是否执行（坐标需真机校准）；② B 类 7 项按"083 原生不创建"维持不改（除非用户明确要偏离原生）；③ ReqLv 需服务端字段，授权与否另议。
- 信心门控：A/B 分类、SP_ 全集、ID→handler、WZ 节点存在性 4 条声明均有本轮工具输出支撑；坐标类声明已如实标注需校准。
