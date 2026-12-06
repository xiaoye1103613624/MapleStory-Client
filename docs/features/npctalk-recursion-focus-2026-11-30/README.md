# ESC闪退/无法输入/软键盘面板 真根因修复（2026-11-30）

前几轮全改错了方向（改 UISoftKey 焦点、喇叭 TextNoPanel），真机全否。这轮子代理通读全链路找到真根因——三个现象是一条链。用户点破关键："softKey 都用物理键盘，软键盘只有二次密码(PIC)才用，当前客户端没有二次密码输入。"

## 真根因（行号级）

### 1. ESC 闪退 = 无限递归栈溢出
- `UIStateGame::remove`（UIStateGame.cpp:1254）:1266 `element->deactivate()` → `UISoftKey::deactivate`（UISoftKey.cpp:226）→ `UI::remove(SOFTKEYBOARD)` → `UIStateGame::remove` 重入，此时 :1269 的 `element.reset()` 还没执行 → 又 deactivate → **无限递归 → 栈溢出**。
- ESC 派发白名单同时含 SOFTKEYBOARD(:482) 与 NPCTALK(:506)，get_front 取最上层的 SoftKey，ESC 必触发。
- 修复：UIStateGame 加 `bool removing` 重入守卫（h:88 + cpp remove 开头 guard{removing}），重入直接 return。

### 2. 弹窗无法输入 = UISoftKey 每帧抢焦点+关 IME
- `UISoftKey::update`（UISoftKey.cpp:208）每帧 `textfield.set_state(FOCUSED)` → Textfield::set_state（Textfield.cpp:156-159）→ `UI::focus_textfield(this)` 抢走全局 focusedtextfield；且 `end_ascii_text_input()`(:214) 关掉 IME。
- 与 NPC 输入框（UINpcTalk AskBoxText，需 IME，accept_unicode=true）同时打开时，NPC 框焦点被抢、IME 被关 → 打不进字。
- 修复：update 里 `set_state(FOCUSED)` 和 `end_ascii_text_input()` 都限制为 `mode == Mode::Pic`。普通文本构造期聚焦一次即可。
- 这是**一类问题**：任何两个 textfield 同时存在（聊天栏+SoftKey）都会中招。

### 3. 左上软键盘面板 = 普通文本 SoftKey 默认画键帽
- UISoftKey 默认 Mode::Text（h:50）会画 37 键面板；未显式传 Mode 的调用点（UIDelivery.cpp:184 / UIGuild.cpp:293 等 30 处）全中招。
- 用户口径：普通文本一律物理键盘、不画面板；只有 PIC 画键盘。
- 修复：h:50 默认参数 Mode::Text → Mode::TextNoPanel；cpp:184 转发构造同步；2 处显式 Mode::Text（UIAuction.cpp:252 输单价 / UICashShop.cpp:871）改 TextNoPanel。PIC 调用点（UICharSelect 等）显式传 Mode::Pic 不受影响。

## 前几轮的错误（诚实记录）
- 我加 `focus_textfield(&textfield)` + `deactivate 里 remove_textfield()` → deactivate 震荡（trace 479KB 全 deactivate、零 send_key），三项全更坏；已全部回退。
- 我在 UISoftKey/喇叭上改焦点、TextNoPanel 找错了对象——弹窗是 UINpcTalk 的 AskBoxText，软键盘是独立 UISoftKey，闪退是递归。

## 编译/部署
- build EXITCODE=0，SHA `4ff54b97`，已部署 live。
- 本轮服务端无改动。

## 现金装卸载（未闭环，诚实）
- 我上轮改了 UnequipItemPacket 加 cash 参数发 -(BP+100)，判 cash 用 `get_item_id(EQUIPPED, slot+100)!=0`，但真机仍卸不下。
- 可能：判 cash 条件在真机不成立，或服务端 key 符号口径与假设不符。需运行时 trace 确认实际发出的 src。
- **本轮未再动这项**，避免又是没验证的盲改。列为待查。

## 真机复验（未验，不宣称修复）
1. ESC 关软键盘/NPC 对话不闪退
2. NPC 输入框能用物理键盘输入中文/英文（IME）
3. 普通文本输入不弹左上软键盘面板
4. 现金装双击/拖拽卸载（已知仍待查）

## 诚实边界
全部源码只读取证 + 编译 + 部署证据，未真机点测。递归链/抢焦点/面板口径源码确凿，但触发调用点仍需真机确认。登录器可能回滚 exe，重验前实时核对 live SHA=4ff54b97。
