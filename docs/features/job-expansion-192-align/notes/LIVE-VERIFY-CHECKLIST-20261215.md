# 龙神/双刀全链真机验收清单（2026-12-15）

> 本轮已完成代码/资源修复并部署，但**全部为静态证据，未真机发包验证**。下列项需你手动跑并勾选。
> live exe SHA 实时核（16:42 最终部署，含技能书+家族号段+多SP槽+龙神龙/蛋面板全部修复）：`58791c04bf807b875a4867633f50660e5684f1df10e0461b9109c4b94d1926f4`，mtime 2026-12-15 16:42。
> 注意：登录器会回滚 exe（15:32 实测把 14:16 的 `09a83c29…` 回滚成 `c47286e8…`），跑之前先
> `Get-FileHash E:\MXD\BeiDou-Client-xy\MapleStory.exe -Algorithm SHA256` 复核；若不是上面的值，说明被回滚，
> 需重新部署 `_xy_test_temp\build-evan-panel-20261215\out\MapleStory.exe`。

## 本轮改动（已部署）
- 服务端 `wz/Skill.wz/2001.img.xml`：修复结构，105 个 2001 技能移入 `<skill>` 节点（原被 SkillFactory 漏读）。
- 服务端 `wz/Skill.wz/{2001,2200,2210..2218}.img.xml`：从 095 PLUS2 合入 32 个龙神缺失技能（含龙息 22121000/22151001/22181001、龙 thrust 22141001、360 火焰轮 22171003 等）。
- 客户端 `IO/UITypes/UISkillBook.cpp`：家族号段并入（龙神 2211/2214/2217、双刀 431/432），按 id 去重，修技能书错页空白。已编译部署。
- live `Data/Skill/{114,124,...,534}.img`：30 个 6转技能补 `action/0` 权威动作串（common/damage 本已齐）。已 orange-wz probe 验证。
- **多 SP 槽**：`Net/Login.h` StatsEntry 加 `sp_slots`；`LoginParser.cpp:191-206` 把 Evan SP 表按 0 基槽位落库（原来只消费丢弃）；`CharStats.h/.cpp` 加 sp_slots 存取；`SetFieldHandlers.cpp:392` 进场同步；`PlayerHandlers.cpp` CHANGE_STATS 的 SP 按表解析（原来 read_short 错位）；`UISkillBook.cpp` 的 `skill_sp_slot/current_sp_for_skill/can_raise/change_sp` 按技能所属槽显示与门控。修的是"龙神 SP 恒 0 加不了点"硬阻断。已编译部署。
- **龙神专属龙/蛋技能面板（本轮新增，据原生 IDA 逐字复刻索引规则）**：见下方专章。已编译部署。
- 服务端已重启（PID 40292），无 XML 解析错误。

---

## A. 建角（预期：成功，不弹删除角色/报错）
- [ ] A1 创角页第 1 页点「龙神」→ 弹龙神确认框（不是双刀）；点「双刀」→ 弹双刀确认框。
- [ ] A2 龙神命名确认 → 进入 `900010000` 教程图，角色 Job=2001，身上有龙/羽毛新手装。
- [ ] A3 双刀命名确认 → 进入 `103050000` 教程图，角色 Job=0（新手），非“删除角色”提示。
- [ ] A4 角色列表里能看到新角色，重登后仍在。

## B. 龙神十转（NPC Mir 1013000，预期 10 跳全通）
- [ ] B1 10 级：2001→2200
- [ ] B2 20 级：2200→2210
- [ ] B3 30/40/50/60 级：2210→2211→2212→2213→2214
- [ ] B4 80/100/120/160 级：2214→2215→2216→2217→2218（满转）
- [ ] B5 每转后 HUD 职业名正确（locale job.221x），主属性为 INT（非 STR）。

## C. 双刀转职（预期 5 段全通）
- [ ] C1 10/20/30 级 NPC 1056000：0→430→431→432，10 级发 katara `1342000`。
- [ ] C2 70 级 NPC 2020011：432→433。
- [ ] C3 120 级 NPC 2081400：433→434。
- [ ] C4 副手 KATARA 可装备（`equip.type.KATARA`）。

## D. 技能书显示（本轮修复重点）
- [ ] D1 龙神技能窗：1转页有 2200 技能；2转页能看到 2211 技能（冰/雷）；3转页有 2214；4转页有 2217（火魔/炎术）——**不再空白**。
- [ ] D2 龙神核心攻击技能在图鉴/技能书有名有图标：冰河锁链 22121000、火焰吐息 22151001、烈焰 22181001、龙 thrust 22141001。
- [ ] D3 双刀技能窗：1转 430、2转 431/432、3转 433、4转 434 各页有技能、有名有图标。
- [ ] D4 把技能拖到快捷栏，图标正常显示（非空白格）。

## E. 技能释放 + 伤害（最关键，验证“真的能打”）
- [ ] E1 龙神：学 22001001/22111000 后按键释放，有施放动作、有伤害数字、怪掉血。
- [ ] E2 龙神龙息系（22121000/22151001/22181001）：学满后释放，有龙息特效、能击杀怪（这是上一版完全缺的核心）。
- [ ] E3 双刀：4301004/4341002 释放，有动作、有伤害数字、怪掉血。
- [ ] E4 katara 副手装备后，普攻/技能动作不崩、不出现空动作。

## F. 6转 HEXA（本轮补 action）
- [ ] F1 用快速转职脚本给双刀 4361500/4361504，施放有专属动作（`6thKarmaBlade`/`6thYamazDecree`），不是武器默认动作。
- [ ] F2 伤害数字正常、怪可击杀（common/damage 本已齐，本轮只补动画）。
- [ ] F3 抽验另一个职业（如 112 英雄 1141500、532 火炮 5341500）：动作与伤害均在。

## G. 龙神多 SP 槽加点（本轮新增，验证"能加点"）
- [ ] G1 龙神升到 10 级转 2200 后，技能窗顶部 SP 显示 >0（不再恒 0）；可点「+」给 2200 技能加点，等级上升、SP 减少。
- [ ] G2 继续 2210/2211（二转页）、2214（三转页）、2217（四转页）：各转职后的 SP 分开计数（各自职业槽），不会互相串用；每页 SP 与该职业剩余点一致。
- [ ] G3 2001 初心页：SP 来自服务端表槽 0，能给 2001 初心技能加点。
- [ ] G4 转职/加点后技能窗即时刷新 SP（CHANGE_STATS 增量 SP 表解析正确，后续字段无错位——观察技能/血蓝/经验显示正常）。
- [ ] G5 对照：普通职业（如冒险家/双刀）SP 仍走单槽，加点行为零回归。

---

## 失败信号与回滚
- 若客户端启动崩溃（0xc0000374）或技能窗全空：优先怀疑资源包 key/结构，回滚路径见下。
- exe 回滚：`MapleStory.exe.bak-before-skillbook-20261215`（14:16 版）、`MapleStory.exe.bak-before-multisp-20261215`（15:32 回滚版）、`MapleStory.exe.bak-before-evanpanel-20261215`（16:42 前面板版）。
- 6转 img 回滚：`E:\MXD\BeiDou-Client-xy\Data\Skill\_bak_hexa_action_20261215\`。
- 服务端 XML 回滚：`E:\project\BeiDou-Server_s9\gms-server\wz\Skill.wz\_bak_evan_merge_20261215\` 与 `2001.img.xml.bak-2001-structure-20261215`。
- 回滚任一后需重启服务端再测。

## H. 龙神专属龙/蛋技能面板（本轮据原生 IDA 复刻，待真机确认）
> 证据链（原生 083 谱系客户端 MapleStoryT，IDA MCP 13340，输入 `MapleStoryT.exe` 带符号 IDB）：
> - 字符串 `UI/UIWindow2.img/SkillEx/main/Dragon/%d` @0x25198b0、`.../egg/%d` @0x2519860 各唯一命中；xrefs 指向 `CUISkillEx::OnCreate @0x15e4510`（0x18bc 字节）。
> - 反编译 `OnCreate`：先 `CUIWnd::OnCreate(sUOL:".../SkillEx/main/backgrnd")`，随后按 quest 状态取 egg 索引、按 `get_job_level` 取 Dragon 索引，`CAnimationDisplayer::LoadLayer` 载入 → `m_pLayerDragon` / `m_pLayerGlow`，再 `IWzGr2DLayer::Animate(GA_REPEAT)`。
> - 反编译 `get_job_level @0x4bbab0` → Evan 走 `get_evan_job_level @0x4bba50`（逐字 switch）：2001/2200/2210→1；2211-2213→2；2214-2216→3；2217-2218→4。
> - 反汇编 `15e5a4c/15e5a50`：`Dragon/%d` 的 `%d` = `get_job_level(job)` 结果；egg 分支 `15e5a81`(quest 22130 完成→push 3)/`15e5a91`(quest 22011→push 2)/`15e5adc`(push 1)。
> - 资源实测（orange-wz，GMS IV TSPHKw==）：live `UIWindow.img/SkillEx/Dragon` 10 组（1/2/3/5/7/9 各 12 真帧=72，4/6/8/10 是 UOL 别名 ../3 ../5 ../7 ../9），`egg` 3 组共 14 帧；149 canvas 全 ARGB8888、PNG 可解码。
>
> 逐字复刻部分：Dragon/egg 索引规则、资源路径、动画循环（GA_REPEAT≈本端 Animation 默认循环）。
> 本端适配（非逐字节，如实标注）：原生锚点取 `backgrnd` 层 Getlt()，本端以技能窗 position 为锚、逐帧 origin（如 Dragon 首帧 -118/-79）由 DrawArgument 应用；面板绘制在技能行之前（作背景装饰），与原生"backgrnd 之后加载龙层"的 z 序一致。
> 代码：`IO/UITypes/UISkillBook.{h,cpp}` 的 `load_evan_panel/draw_evan_panel`（构造走 `change_job` 触发加载，`update()` 推进动画）。
- [ ] H1 龙神（2200/2210 一转）按 K 开技能窗：书封/技能行背后出现小龙动画（Dragon/1，64×63 逐帧循环）。
- [ ] H2 二转（2211-2213）：龙变成更大形态（Dragon/2，78×72）；三转（2214-2216）Dragon/3；四转（2217-2218）Dragon/4（别名 ../3）。
- [ ] H3 初心 2001：不显示龙（原生 job==2001 不走 Dragon 分支），符合复刻。
- [ ] H4 完成 egg 相关任务后技能窗出现蛋（egg/1|2|3，木箱+绿光），随任务推进切换形态。
- [ ] H5 龙/蛋动画持续循环、不卡顿、不闪烁；技能文字/图标仍清晰可读（龙层在技能行之下）。
- [ ] H6 非龙神职业（冒险家/双刀）技能窗无任何龙/蛋层，零回归。

## 未覆盖（如实声明）
- 龙/蛋相对 backgrnd 的**精确像素锚点**：原生用 COM `GetLayer(backgrnd)->Getlt()` 取，本端改用窗口 position + 帧 origin（等价语义、非同一坐标系）。若 H1-H5 发现龙位置偏移，需真机截图比对再微调锚点常量——这是已知的本端适配点，不是逐字节还原。
- 本端 7 页签模型下龙神 10 转仍压到 4 页；技能可见靠家族号段并入（已完成）。
- **Evan 多 SP 槽**（G 组）与**龙/蛋面板**（H 组）均为静态代码+IDA 证据，真机发包验证为零，待你实测。
- 未做任何真机发包验证；上表全部待你实测。
