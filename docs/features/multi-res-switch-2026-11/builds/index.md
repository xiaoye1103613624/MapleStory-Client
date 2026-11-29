# 构建索引

| 字段 | 值 |
| --- | --- |
| 命令 | `tools\build_smoke.bat`（Release / x64 / v142） |
| 结果 | `EXITCODE=0`；GATE OK |
| 部署 | `E:\MXD\BeiDou-Client-xy\MapleStory.exe` |
| 时间 | 2026-11-24 12:07:46 |
| 大小 | 5,655,552 B |
| SHA256 | `D09D7F898543964E9B746B82B2C5534DAADD295106211206733F694A47A4EFCD` |
| 仓库归档 | `build-multi-res-switch-20261124/MapleStory.exe` (+ `.pdb`) |
| 日志 | 仓库根 `build_log.txt`（git-ignored） |

## 统一构建（2026-11-24 15:38，最终 live）

| 字段 | 值 |
| --- | --- |
| 触发 | 13 个源码文件晚于 12:07 旧 live（Wave5 旁路门控等）→ 从统一工作树重构建 |
| 命令 / 结果 | `tools\build_smoke.bat` → `EXITCODE=0`，GATE OK |
| 部署 | `E:\MXD\BeiDou-Client-xy\MapleStory.exe`（OutDir 直出） |
| 时间 / 大小 | 2026-11-24 15:38:15 / 5,738,496 B |
| SHA256 | `8A5E41DEEF3F26809AD7888B214AB72A3E714EA873C242F18C821FF87373ABF1` |
| 含改动 | 多分辨率门闩 + 键盘 QA（键表/Event/Family diag）+ Wave5 旁路门控（`Util/UiWindowOpen.h`） |
| 归档 | `build-unified-20261124-1538/MapleStory.exe` (+ `.pdb`) |
| 僵尸进程 | 5× `taskkill /F` Access denied，未挡链接覆盖；按用户口径后续先杀后启 |
