# 旧创角页缺陷全清单（2026-11-26 只读勘察）

> 证据口径：[SRC]=当前工作树源码（HEAD 900a2506）; [DOC]=文档记录; [LIVE]=落盘产物; [DEVICE]=真机点测（**本轮未做任何真机验证**）。行号均为当前工作树。
> 用途：W0 开关 + W2 缺陷修复的逐条验收基线。禁止把任何"已闭环/已修复"当真机验收。

## 0. classic vs modern 与配置开关

- classic 页1：`UIRaceSelect::init_classic()` UIRaceSelect.cpp:83-298，五卡 `classic_classes[0..4]` :61-65，卡节点 `RaceSelect/{knight,normal,aran,evan|Evan,dual|dualBlade}` :119-125，LocalPng 兜底 :174-209。
- classic 页2：`UICommonCreation::init_classic()` :425-747，命名态→step4 外观态，(323,150) 面板 :641-643，MakeCharInfo Info/Premium/Orient 池（LoginUiAssets.cpp:94-121）。
- modern 页1：`init_modern()` UIRaceSelect.cpp:300-440，`RaceSelect_new["order"][35]` 书架，5 项禁用白名单 :372-379。
- modern 页2：UICommonCreation.cpp:133-424，`CustomizeChar/<classType>` 三态，evan/dual 回落 adventurer 板 :171-175。
- **当前走 classic**，由资源探测硬决定：`use_classic_race_select()` Util/LoginUiAssets.cpp:58-69（调用 UIRaceSelect.cpp:67）；`use_classic_creation()` :71-74（调用 UICommonCreation.cpp:117）。
- **无任何配置开关**：Configuration.h/.cpp 无对应 Setting（仅 ui.position.partyrace :185/:310、HudTheme ui.theme 无关）。新 toggle 必须同时覆盖上述两函数，否则页1/页2 混合。

## 1. 缺陷表

| id | 描述 | 证据 | 严重度 | 状态 |
|---|---|---|---|---|
| D01 | live Login.img 未合入 evan/dual 卡，job3/4 回落 aran/normal 或 LocalPng | [DOC] fusion README:33,36,59-61；login-img-merge:11-12；[LIVE] Login.img 7,212,655B vs Login.img.new 7,409,271B，bat 未执行；[SRC] UIRaceSelect.cpp:123-124,174-209 | P1 | still open（需关端应用 .new） |
| D02 | 五卡真机点选（尤其 job3/4）从未做 | fusion README:36,61；ASSESSMENT:26,61 | P1 | unverified-on-device |
| D03 | 端到端「确定→CREATE_CHAR」本端未验收；VS2019 canon 线 0xC0000374 | CHARFIX-REPORT:6,122,135-153；dual-path README:358-360；[SRC] UICommonCreation.cpp:1205-1222,1304 | P0/blocking | unverified-on-device |
| D04 | EVAN validator/武器白名单在外部 s9 仓，本仓无法核实 | CHARFIX-REPORT:21-29,128-131 | P1 | unverified（跨仓） |
| D05 | step4 charSet 绝对落点 (323,150) 为低置信度推导 | [SRC] UICommonCreation.cpp:641-643；[DOC] README:204,273；native-step4-layout.md:16,77；native-evidence.md:121 | P2 | still open / needs-config |
| D06 | statTb 落点、charAlert 显示时机无 xref；charAlert 未绘制 | [SRC] UICommonCreation.cpp:1157-1158；[DOC] README:275；native-evidence.md:124 | P2 | still open |
| D07 | 性别/发色按钮无专属资产，复用 BtLeft/BtRight | [SRC] UICommonCreation.cpp:703-708,711-728；[DOC] native-step4-layout.md:92-93 | P2 | still open（资源缺口） |
| D08 | scroll 帧有 delay 但因尺寸不匹配故意不绘制（叠加重影） | [DOC] README:251-252；native-step4-layout.md:61-62；[SRC] cpp:1102-1163 无 scroll | P2 | known gap（设计性不修） |
| D09 | 名字白字 + set_text_shift(0,15) 为字体度量推导，未实机微调 | [SRC] UICommonCreation.cpp:508,518-519；[DOC] README:182,203 | P2 | unverified-on-device |
| D10 | 参考端截图曾被误当本端验收证据（文档已自我更正） | CHARFIX-REPORT:92 | P1(流程) | documented；本端渲染仍未实测 |
| D11 | evan/dualBlade 复用战神雪原场景 + 战神命名模板 | [SRC] UICommonCreation.cpp:478-485,593-596；[DOC] CHARFIX-REPORT:53,116 | P2 | still open（资源约束） |
| D12 | 卡面文字硬编码中文，未走 locale | [SRC] UIRaceSelect.cpp:290-296；[DOC] ASSESSMENT:25 | P2/i18n | still open |
| D13 | version.prefix locale 键存在但代码硬编码 "Ver. " | locale/en-US.ini:237, zh-CN.ini:239；[SRC] UIRaceSelect.cpp:86,303；UICommonCreation.cpp:136,527 | P2/i18n | still open |
| D14 | createLimitNum.draw("10",…) 硬编码 + TODO | UICommonCreation.cpp:1001-1003 | P2 | still open（modern） |
| D15 | BtViewAll 兜底 img 实为"查看世界地图"，须 PNG 覆盖 | [SRC] UICommonCreation.cpp:554-573；UIRaceSelect.cpp:250-265；[DOC] README:98 | P2 | still open |
| D16 | modern 书架仅启用 5 职业；192 order/192（30项）未采用 | [SRC] UIRaceSelect.cpp:318,372-379；UIRaceSelect.h:68；[DOC] ASSESSMENT:30,50 | P1 | still open / needs-config |
| D17 | modern page2 evan/dual 回落 adventurer 板，非原生 2001/000_1 | [SRC] UICommonCreation.cpp:171-175；[DOC] ASSESSMENT:51 | P1 | still open |
| D18 | get_corrected_class_index() 未命中返回原 index，调用方按它索引向量 → 潜在越界 | [SRC] UIRaceSelect.cpp:1027-1035（用于 :500,:511,:549-553,:574） | P1 潜在崩溃 | still open（modern） |
| D19 | 跨版本资源必须 batch_convert_key(192零IV→GMS, verify:true) + probe；StatusBar3 未转 key 致 0xC0000374 | AGENTS.md §3.1；ASSESSMENT:58,90-91 | P0 if violated | needs-config（启用新页硬门禁） |
| D20 | 换发型时 hairColorIndex 未按新色池 clamp 且 get_hair() 未判空 | UICommonCreation.cpp:1596-1622（对比安全实现 :1789-1791,:1821） | P1 潜在越界 | still open（实测潜在） |
| D21 | 名字校验只查 UTF-8 码点长度+禁词，未限制服务端字符类，set_accept_unicode(true) 放过符号 | [SRC] UICommonCreation.cpp:1426-1482,:512；UIRaceSelect.cpp:720-734；[DOC] CHARFIX-REPORT:31-36 | P1 | still open（部分修复） |
| D22 | BtSelect 缺资源时回退手工 MapleButton，丢 origin 补偿 → 白槽裸露重现 | [SRC] UIRaceSelect.cpp:269-280；[DOC] img-node-layout.txt:23-29；README:179,188 | P2 | still open（潜在回退） |
| D23 | 残留调试后门：C 翻转 classic_mode、G 翻转 female 且未重算池/行状态 | UIRaceSelect.cpp:708-712；UICommonCreation.cpp:1089-1093 | P2 | still open（与新 toggle 冲突） |
| D24 | 场景清理依赖 4 处显式 reset_creation_scene()，析构因 unique_ptr::release() 是死代码 | [SRC] UICommonCreation.cpp:55-63,1306-1318,1346-1378,1505-1508,2466-2469 | P2 脆弱 | mitigated but open |
| D25 | 五卡压缩到 (40,90)..(560,90) 偏离原生三卡 (104,79)/(293,79)/(511,80)；192 卡 121×136 vs 经典 ~181×222 致热区风险 | [SRC] UIRaceSelect.cpp:129-134,218-220；[DOC] ida-race-select-wnd.md:16-21；card-slot-map.md:46-48 | P2 | unverified-on-device |
| D26 | 原闪退根因（order[0..5] 越界）已修：模式门闩 + order 补位 | UIRaceSelect.cpp:67,324-329；dual-path README:12 | P0 | fixed in code（toggle 强推 modern 到无资源端会回归） |
| D27 | 命名确认后角色/名字消失已修：confirmed_name + newCharLook.draw；step4 不再同屏双板 | UICommonCreation.cpp:990-994,1106-1108；README:181 | P1 | fixed in code / 本端真机未验 |
| D28 | step4 假 BtCheck 按钮与九行错序已修：重排脸/发型/发色/肤/上衣/裤子/鞋子/武器/性别，骰子透明热区 | UICommonCreation.cpp:690-708,735-737；README:291-296 | P1 | fixed in code |
| D29 | 发包 11 字段顺序/宽度、hair+hairColor 拆分、job 0..4 映射当前源码对齐 | CharCreationPackets.h:45-62；UICommonCreation.cpp:1247-1304；CHARFIX-REPORT:42,46 | — | fixed/aligned（D03 真机空白仍在） |

## 2. 结论

1. 无现成开关；新配置必须同时覆盖 Util/LoginUiAssets.cpp:58-69 与 :71-74。
2. OLD/classic 缺口：D01 资源未应用、D02/D03 无真机验收、D05-D15 低置信度几何/i18n、D20-D25 潜在代码缺陷。
3. NEW/192 非即插即用：D16-D19（仅 5 职业可用、evan/dual 冒用 adventurer 板、30 职业 order/192 未用、跨钥转换硬门禁）。
4. 所有"已闭环/已修复"仅源码/构建层；**未发现任何同端、带部署 SHA 的发包真机证据**，不得把参考端截图或源码结论当验收。
