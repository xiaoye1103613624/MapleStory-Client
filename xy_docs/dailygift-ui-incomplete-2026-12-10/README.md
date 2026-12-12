# 192 每日礼物 UI/功能残缺补全 — 交付记录（2026-12-10）

## 一句话结论
用户所说「高版本每日签到（=192 每日礼物 UIDailyGift）残缺、UI 不完整」的根因是**加载了残缺背景图 backgrnd 而非完整版 backgrnd2**，叠加**格子几何/按钮命中区按旧图 741×647 写死**。协议与服务端经逐字节核对无缺口。本轮一次性补齐资源层 + 渲染/几何层 + 交互命中层，构建通过（error=0），部署与真机点测待用户。

## 七问结论 / 解析摘要 / 修改点 / 证据
见同目录 `开发详细文档.md`（七问 + 业务流程 + M1-M6 行号级修改点）与 `需求文档.md`、`测试文档.md`。

## 改动文件（仅 UIDailyGift 单功能路径）
| 文件 | 改动 |
| --- | --- |
| `IO/UITypes/UIDailyGift.cpp` | 背景 backgrnd→backgrnd2（带兜底）；新增 `draw_native_kill_count` 动态画真 kill_count；构造函数与 `send_cursor` 的关闭/格/CLAIM 命中区按当前窗尺寸（原生 741×677 / 灰盒 560×520）取，修复"可领点击偏移/领取无反应"。 |
| `IO/UITypes/UIDailyGift.h` | 原生几何 X0=9/Y0=113/step=103/W=102/H=101/WinH=677（PIL 扫描 backgrnd2 白框定值）；新增 `draw_native_kill_count` 声明。 |

**未改**：协议 opcode/字段序、服务端、UIDailyCheckin、其它窗、live 资源源文件、公共 API。

## 关键证据
- orange-wz 导出 live `DailyGiftStage.img`：backgrnd 741×647（残缺：3 规则/错乱日期条/无计数框）vs backgrnd2 741×677（完整：5 规则/计数框/正确标题）。证据图归档于 `docs/features/daily-gift-192-native/evidence/backgrnd*_*.png`。
- 格子几何 PIL 实测：X 分隔 8/112/215/318/421/524/627/730，Y 分隔 112/215/318/420/523 → 旧值 Y0=141/H=72 使图标偏下压边。
- 字符串探针证伪"live 回滚导致 DailyGift 丢失"：`dailygift.claim_ok`/`dailygift.level_gate`/`DailyGiftStage.img` 在当前与各备份 exe 均为 1。
- 服务端 `PacketCreator.java:375-397` 与客户端 `WaveAShellHandlers.cpp:3459-3633` 字段序逐字节一致；`beidou.xy_daily_gift_reward` 28 行奖励齐全。

## 验证状态
- [x] MSBuild Release x64 EXITCODE=0，error=0，产物 SHA=`dbbe351ebad91249568bb68a7a8efc416f4a4bd7925b26cc28ac7b1c3bc9916b`。
- [x] 新 exe 逻辑探针 `dailygift.claim_ok`=1。
- [x] **部署到 live（2026-12-10 18:45:57）**：用户授权后结束客户端进程→备份旧 exe(`MapleStory.exe.bak-08716bcd-20261210`)→原子替换→实时核对 live SHA=`dbbe351e…`（与构建产物一致）。未改 locale/资源。登录器仍可能回滚，真机验证前后须再次实时核对。
- [ ] **真机点测**：未执行（agent 无 GUI 权）。步骤见 `测试文档.md` §4。声明"已修复/已部署"前必须完成这两项。

## 回滚
M1-M6 均在 UIDailyGift 单文件路径，可 git 逐条回退；未改任何 live 资源源 `.img`。

## 残留风险
- 几何定值来自 PIL 像素扫描，真机可能需 ±几 px 微调（尤其计数框数值右对齐坐标 countPos0=677）；须真机截图复核。
- 计数框数值用自绘 `digit_glyphs` 而非原生 term/count 精灵，字形可能与烧录图风格略有差异——真机观感确认后再定是否换用原生精灵。
