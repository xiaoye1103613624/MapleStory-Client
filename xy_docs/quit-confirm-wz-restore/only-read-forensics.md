# 退出确认恢复 WZ Notice/text 位图绘制 — 只读取证报告

> 证据口径：IDA MCP 13337（Angel v83 IDB）+ orange-wz MCP 10012（live Login.img）+ 当前端源码。全部只读；未改业务代码 / WZ / IMG / 配置。真机未点测。

## 一、原生退出确认用的 WZ text 帧（IDA 钉死）

| 项 | 值 | 来源 |
| --- | --- | --- |
| IDB | `E:\MXD\反编译IDA\v83\`Angel.i64`（imagebase 0x400000，Hex-Rays 就绪） | `server_health` |
| 退出确认弹窗函数 | `sub_5FC272` @ `0x5FC272` | 反编译 |
| 关键调用 | `CLoginUtilDlg::YesNo(a1=53, a2=this+125)` @ **`0x5FC299`** | 反编译原文 `result = CLoginUtilDlg::YesNo(a1: 53, ...)` |
| 交叉印证 | `CLogin::GotoTitle` @ `0x5FC142`，`0x5FC17E` 调 `YesNo(a1=7)` → WZ text/7 = "要回到首页吗？" | 反编译，证明 a1 就是 text 帧号 |
| 间接调用链 | `0x624D02` `call sub_5FC272`（跳表消息分发，push 1 + bool） | disasm |
| 入口族 | `CLoginUtilDlg::YesNo(0x60EB58)/YesNo2(0x60ED72)/Notice(0x60F024)/Error(0x60F119)` 均 `Init(mode,a1)`，`Init@0x60F799` 把 a3(message) 存 `*(this+56)` | 反编译 |
| 弹窗背景 | `SP_1326_UI_LOGINIMG_NOTICE_BACKGRND_0`，`CreateFadeWnd(362,219,...)` — 与当前端 backgrnd 362×219 一致 | 反编译 |

**结论：原生退出确认 message/text 帧号 = 53。**

## 二、orange-wz 定位该帧（live 逐帧导出 + 逐张核读）

- 端点：`http://127.0.0.1:10012/mcp`，key = 128B `DEFAULT_KEY`（`tools/_gms_key_128.b64`）+ IV `TSPHKw==`（GMS），`exclusive:false`，单会话 `load_files → get_node_detail → unload_all`（`rootCount=0` 收口）。
- live 根：`E:/MXD/BeiDou-Client-xy/Data/UI/Login.img`，`Notice/text` 共 67 帧（0–58、81–83、91–95），全部 `CANVAS_PROPERTY`。
- 导出脚本：`_forensic_png/export_notice_text.py`（base64→PNG），产物 `_forensic_png/alltext/text000..095.png` + `manifest.json`；联系表 `alltext/contact_sheet.png`。
- **text/53 = "Are you sure you want to exit?"**（221×56，ARGB8888，PNG sha256 `9f594c62af0c312d2cc7cbec05816c884c6fe0a0223b2ac80e4ba984d87c7a16`）→ 与 IDA message 53 完全对上。
- 交叉：text/7 = "要回到首页吗？"（对应 `GotoTitle` 的 `YesNo(7)`），证明帧号语义一致。
- **差异披露**：用户参考端截图文案"一定要出吗？"在 live WZ 67 帧中不存在；live text/53 是英文。该文案应为 CMS/高版本本地化差异。**不能把参考端截图当本端素材**，本端只能拿到英文位图。若必须中文位图，需另行从参考端客户端导出 text/53 中文版入库（超出本次只读范围）。

## 三、当前端行号级改法（UIQuitConfirm）

源码：`IO/UITypes/UILoginNotice.cpp` / `.h`（revision cpp `8d19fe74…` / h `ca1f731d…`）

现状：
- `UILoginNotice.h:111-139` `class UIQuitConfirm`；`:136-138` 字段 `Text confirm_text; Point<int16_t> text_pos;`，注解"不再依赖 WZ 英文字图"。
- `UILoginNotice.cpp:252-296` 构造函数；`:254-257` 取 `notice`/`backgrnd`/`bt_yes`/`bt_no`；`:273-279` `confirm_text = Text(... Locale::text("login.quit_confirm") ...)`；`:281-286` 算 `text_pos`；`:288` `sprites.emplace_back(backgrnd)`；`:290-293` 双按钮。
- `UILoginNotice.cpp:298-302` `draw()`：`:301` `confirm_text.draw(position + text_pos)`。
- 优势证据：`UILoginNotice.cpp:106` 已有 `const Texture text_tex(Notice["text"][message])`、`:167` `sprites.emplace_back(Notice["text"][message], Point(text_x,13))` 的位图消费范式可复用。
- 枚举：`UILoginNotice.h:148-203` `Message` enum，`CONFIRM_EXIT = 53`（脚本精确解析），与 IDA/WZ 帧号三者一致。

### 推荐改法（位图为主 + locale 兜底，最小改动）

1. `UILoginNotice.h:129-139` private 区：新增 `Texture quit_text_tex;` 与 `bool has_quit_text_tex = false;`（`Text confirm_text; Point text_pos;` 保留作兜底，不删）。
2. `UILoginNotice.cpp:252-296` 构造函数，在 `:257` 取到 `notice` 后、`:273` 之前插入：
   ```cpp
   nl::node quit_text_node = notice["text"][Message::CONFIRM_EXIT]; // = 53，与 Angel v83 YesNo(53) 对齐
   if (quit_text_node)
   {
       quit_text_tex = Texture(quit_text_node);
       has_quit_text_tex = true;
   }
   ```
   并把 `text_pos` 计算改为按位图尺寸居中（复用 :107 的 `(bg_w - tex_w)/2` 范式，y 沿用原生 13 或当前 281-286 的居中算法，二选一需真机对齐）。
3. `UILoginNotice.cpp:298-302` `draw()`：`:301` 改为
   ```cpp
   if (has_quit_text_tex)
       quit_text_tex.draw(position + quit_text_pos);   // 走 WZ 位图，恢复原生绘制
   else
       confirm_text.draw(position + text_pos);         // WZ 缺帧时 locale 兜底，避免空白
   ```
4. 边界：`Texture` 无默认可赋值时，改为 `std::unique_ptr<Texture>` 或 `std::optional<Texture>`（看 `Graphics/Texture.h` 实际接口；当前端其它 UI 用 `Texture(节点)` 直接构造，多数可直接成员构造）。若 `Texture` 不可默认构造，退而在构造里 `std::make_unique<Texture>(quit_text_node)`。
5. 文案风险（必须披露）：live text/53 是英文 "Are you sure you want to exit?"，恢复位图后中文客户端退出确认会显示英文。若要中文，需从参考端导出中文 text/53 走 orange-wz 入库（跨端需按 AGENTS.md §3.1 显式转 key + probe），本次只读未做。

### 备选（不做兜底）
直接把 `:273-279` 的 locale Text 整段删掉、`:301` 无条件 `quit_text_tex.draw(...)`。更贴近原生，但 WZ 缺帧即空白——不推荐（skill「空态可见」门禁）。

## 四、产物与未验项

- 取证脚本：`_forensic_png/_batch_mcp.py`、`_forensic_png/export_notice_text.py`、`_forensic_png/make_contact_sheet.py`（全部只读）。
- 证据输出：`_forensic_png/alltext/`（67 PNG + manifest + contact_sheet）。
- 未验：真机退出确认观感（中/英、位置、双按钮对齐）未点测；参考端中文 text/53 未导出；`Texture` 成员构造可行性未编译验证。以上均如实标注，不声称已实测。
