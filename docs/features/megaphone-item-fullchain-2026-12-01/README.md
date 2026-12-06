# 各版本喇叭道具使用链路全覆盖核对与补全（2026-12-01）

用户问："低版本、高版本的喇叭道具很多种，各种喇叭的使用链路是否都支持？" 本轮逐 itemid 核对五段链路（双击→输入窗→发包→服务端 case→广播），补齐所有确凿缺口。

## 一、喇叭道具全集（handbook/Cash.txt + catalog.tsv）

| 号段 | 道具 | 变体 | 上架 |
|---|---|---|---|
| 5070xxx | Cheap Megaphone | 1 | 未上架（可能有库存） |
| 5071xxx | Megaphone 普通 | 1 | ✅ |
| 5072xxx | Super Megaphone 超级 | 1 | ✅ |
| 5073xxx | Heart Megaphone 心形 | 1 | 未上架 |
| 5074xxx | Skull Megaphone 骷髅 | 1 | 未上架 |
| 5075000-5005 | MapleTV Messenger/Star/Heart/Megassenger/Star/Heart Megassenger | **6** | ✅ |
| 5076000/6001 | Item Megaphone 道具 | 2 | ✅(6000) |
| 5077000 | Triple Megaphone 三行 | 1 | ✅ |
| 5390000/1/2/5/6 | Diablo/Cloud9/Loveholic/CuteTiger/RoaringTiger Messenger 头像 | **5** | ✅ |

## 二、五段链路对照（本轮补全后）

| itemid | 双击→窗 | 发包类 | 服务端 case | 广播 | 状态 |
|---|---|---|---|---|---|
| 5070 | UIMegaphoneBasic | UseMegaphonePacket | default(上轮补) | type3 全服 | ✅ |
| 5071 | UIMegaphoneBasic | UseMegaphonePacket | case1 | type2 本频道 | ✅ |
| 5072 | UIMegaphoneBasic | UseMegaphonePacket(+whisper) | case2 | type3 全服 | ✅ |
| 5073 | **UIArtMegaphone(本轮接线)** | UseMegaphonePacket | default | type3 全服 | ✅ |
| 5074 | UIMegaphoneBasic | UseMegaphonePacket | default | type3 全服 | ✅ |
| **5075×6** | UIMegaphoneBasic(**本轮分支**) | **UseMapleTVPacket(本轮新增)** | case5 | MapleTV 特效+全服 | ✅ |
| 5076×2 | UIItemMegaphone | UseItemMegaphonePacket | case6 | type8 全服 | ✅ |
| **5077** | **UIArtMegaphone(本轮接线)** | **UseTripleMegaphonePacket(本轮新增)** | case7 | type0x0A 全服 | ✅ |
| **539×5** | **UIAvatarMegaphone(本轮接线)** | **UseAvatarMegaphonePacket** | itemType==539 | 头像窗+聊天双显 | ✅ |

## 三、本轮修的缺口（此前"有窗无发包/包格式错配"）

1. **UIArtMegaphone（5073/5077）BtPreView 空体** → 加 `begin_send`：5073 单行、5077 三行（输入按 `|` 分行，对齐服务端 case7）。
2. **UIAvatarMegaphone（539×5）双击只开空窗** → 加 `begin_send`：发 UseAvatarMegaphonePacket（line0+3空行+whisper），服务端 itemType539 收。
3. **5075 MapleTV 包格式错配**（此前走普通喇叭格式，服务端 case5 期望 5 行）→ 新增 `UseMapleTVPacket` 按 tvType=itemid%10 写前置字段 + 5×string + int，UIMegaphoneBasic 按 sub==5 分支（输入按 `|` 拆 5 行）。

## 四、编译/部署
- 客户端 build EXITCODE=0，SHA `86b8d42c`。
- 服务端本轮无改动（上轮的 default 兜底 10:48 已重启生效）。
- live/回滚源三处统一部署（B 方案）。

## 五、真机复验（未验，不宣称已修复）
1. 每种喇叭（尤其 5073/5075/5077/539）双击→输入→确认→全服可见
2. 5075 MapleTV 6 变体：MapleTV 动画窗出现（tvType 分支字段对齐）
3. 5077 三行：`a|b|c` 输入→聊天显示 3 行
4. 539 头像喇叭：头像+文字窗出现，10s 后 CLEAR 自动消失
5. 5074/5070 兜底：广播出现、不吞道具

## 六、诚实边界
- **MapleTV/三行的多行输入用 `|` 分隔的简化 UI**（非原生 5 行独立输入框），协议字段按服务端 case5/case7 精确对齐，但真机观感未验；若原生要求独立多行输入 UI，属体验增强，需真机对照再补。
- 5075 tvType 前置字段按服务端 case5 静态推导（:313-336），tvType 2/3/4 的 receiver/ear 分支未真机抓包验证。
- 全部源码证据 + 编译，未真机发包/点测。
