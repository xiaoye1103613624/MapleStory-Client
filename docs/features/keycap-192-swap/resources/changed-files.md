# 变更资源清单（最终：192 原生青绿套）

> 第一版误用 095 风格橙色套（SHA `7b582b…`）已回滚，下方为纠正后的青绿版。

| 文件 | 操作 | 改前 SHA256 | 改后 SHA256 |
|---|---|---|---|
| `E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img` | 覆盖 33 个 `KeyConfig/icon/*` 位图为 192 `StatusBar3.img` 原生青绿套；其余节点字节不变 | `ab80d0bd4ec5a3cc2e54dccf9844a8387ab0ebfa0962bb9a76e18b1ff8c25958` | `c859e3eed323f6b19122c21214973d02511df9cecad949cc028ba02b555714b4` |

- 改前备份：`E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img.bak-keycap40-20261125-182353`（原始 SHA `ab80d0bd…`）
- 替换节点（33）：`KeyConfig/icon/0..27,50..54`（源：192 `UI_002.wz → StatusBar3.img/KeyConfig/icon`）
- 保持节点（7）：`KeyConfig/icon/100..106`（两端 SHA 本就一致）
- 未触碰：`KeyConfig/backgrnd*`、`KeyConfig/key/*`、`KeyConfig/quickslotConfig/key/*`、按钮、`StatusBar3.img`、源码、exe。
- 右下角快捷键栏因共用 `KeyConfig/icon/*`（`UIStatusBar.cpp:2461-2470`）同步变青绿。
