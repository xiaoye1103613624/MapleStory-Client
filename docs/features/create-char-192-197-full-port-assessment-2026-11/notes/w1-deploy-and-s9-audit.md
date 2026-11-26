# W1 部署记录 + s9 建角链核对（2026-11-26）

> 证据口径：live 落盘 + orange-wz 只读 probe + s9 源码核对；**未做真机点测**。

## 1. live 部署（原子替换，已实时核对 SHA）

| 项 | 前 | 后 |
|---|---|---|
| `Data/UI/Login.img` | 7,212,655 B（无 evan/dual） | 7,409,271 B（RaceSelect 含 `evan`,`dual`） |
| `Data/.nxcache/UI.nx` | 存在 | 改名 `.bak-w0-20261126_181735`（待重建） |
| `MapleStory.exe` | SHA `3c25fd7f…`（17:24，无开关） | SHA `87adc41a…` = W0 构建 SHA，**实时核对 MATCH** |

- 备份：`Login.img.bak-w0-20261126_181735.img`、`MapleStory.exe.bak-w0-20261126_181735`、`UI.nx.bak-w0-20261126_181735`。
- 6 个残留提权 MapleStory 进程 Access Denied 无法结束，但文件 `r+b` 可打开、同目录 `os.replace` 实测 OK，故走"另存 staging + 原子替换"安全流完成（AGENTS.md §3.1）。
- orange-wz probe（GMS128 key，逐会话 unload_all）：live `RaceSelect` children = `[BtSelect, knight, normal, aran, aran1, textGL, evan, dual]` ✓。

## 2. s9 建角链核对（只读，跨仓）

| 检查点 | 证据 | 结论 |
|---|---|---|
| 名字校验 | `BeiDou-Server_s9/.../Character.java:1078` `Pattern.compile("[a-zA-Z0-9\\u4e00-\\u9fa5]{2,12}").matcher(name).matches()` | 权威正则 = 字母数字汉字 2–12；W2 D21 客户端据此补齐 |
| EVAN validator | `MakeCharInfoValidator.java:29-33` `case EVAN -> isMale()?charMale:charFemale` | 已存在 ✓ |
| 武器白名单 | `ItemConstants.java:332-345` job=3 含 `1372005/1382000/1302000/1322005/1312004`；job=4 短刀 | 已存在 ✓ |
| CreateCharHandler | `CreateCharHandler.java:100-127` case 0..4 + default 拒绝 | 与本端 job 0..4 发包一致 ✓ |

D04（EVAN validator/武器白名单跨仓不可核实）→ **核对通过，无缺口**。

## 3. 真机待验清单（交用户回归，本会话未做）

1. 关闭全部旧端 → 启动新 exe（SHA 87adc41a…）→ 确认启动无 0xC0000374。
2. 创角页选择 → 五卡逐卡点选（骑士团/冒险家/战神/龙神/双刀）；尤其 job3/4 卡图是否为专属图而非战神/冒险家回落。
3. 命名 → step4 外观 → 点「确定」发包 → DB `characters` 新增行 job 字段正确（0/1/2/3/4）。
4. 进游戏 → 转职链 → 技能栏 → 存档重登。
5. 切换 `ui.create_char=modern` 重启 → 进书架页确认不崩（仅五职业可用，不假开 30 职业）→ 切回 classic。

> 截图默认视为当前端；若标注参考端则不作本端验收证据。声明"已部署"的 SHA 已实时核对，但登录器可能回滚，回归前请复核。
