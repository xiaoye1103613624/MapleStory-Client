# 三端 IDA 实时桥（tools/ida3.py）· 2026-11-24

## 为什么需要

当前 DSH 会话的工具表里**没有注册** `mcp__ida-pro-mcp__*` / REA 专用工具（Cursor 的 `~/.cursor/mcp.json` 里 ida-pro-mcp 只指向 13339；DSH 的 `mcp_connector.json` 只注册 orange-wz + photoshop）。但三端 IDA MCP 服务本身在跑，`ida3.py` 用 HTTP 直连即可，无需改 DSH 配置。

## 端口映射（server_health 实测 2026-11-24）

| 端 | 端口 | IDB | module | hexrays |
|---|---|---|---|---|
| Angel v83（权威） | 13337 | `E:\MXD\反编译IDA\v83\`Angel.i64` | `` `Angel.exe `` | ready |
| 095（交叉） | 13338 | `E:\MXD\反编译IDA\v095\Maplestory95.i64` | `Maplestory95.exe` | ready |
| 192（交叉） | 13339 | `E:\MXD\反编译IDA\MapleStoryT.i64` | `MapleStoryT.exe` | ready |

## 用法

```bash
cd E:\project\MapleStory-Client
python tools/ida3.py health
python tools/ida3.py 13337 tools          # 66 个工具清单+描述
python tools/ida3.py 13337 find_regex '{"pattern":"is_keydown_skill","limit":20}'
python tools/ida3.py 13337 decompile '{"addr":"0x4fb08f"}'
python tools/ida3.py 13338 analyze_function '{"addr":"0x5d1c80"}'
python tools/ida3.py 13339 xrefs_to '{"addresses":["0x..."]}'
```

注意：`decompile` 参数是 `addr`（不是 addresses）；`find_regex` 参数是 `pattern`（不是 query）。参数不确定先 `tools` 看描述。

## 已验证锚点

Angel `CLogin::GetStepHeight@0x5fc0e4` 实时反编译伪码（与 FOURSOURCE-FINAL A4 证据逐字一致）：

```c
int __thiscall CLogin::GetStepHeight(CLogin *this, int a2) {
  if (*(this + 90) == 4) v2 = *(this + 133);
  else v2 = 0;
  return -8 - 600 * (v2 + a2);
}
```

## 纪律

- 每条差异必须带：函数名/地址 + 伪码或字符串证据 + 来源端端口；缓存证据需注明"取自已落盘 evidence，非本轮实时"。
- 095/192 只作交叉验证，结论以 Angel v83 为准。
- 本桥只做只读查询；`patch`/`set_type`/`rename` 等写类工具**禁止**通过本桥调用（保护 IDB）。
