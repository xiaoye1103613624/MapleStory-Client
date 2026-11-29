# 突破上限 tooltip 原生资源取证结论（2026-11-25）

> 用户要求「3 取 192/TMS 的原生重画突破上限行」。本文件记录只读取证结果：**本地不存在可用于重画该行的原生 canvas/位图资源**。

## 结论

**三个来源全部未命中**——没有任何客户端 WZ/IMG 或服务端 WZ dump 里存在「突破上限武器 / 突破上限 +N / 可突破次数 M」这一行的 canvas/bitmap 节点。

| 来源 | 检索范围 | 命中 |
|---|---|---|
| 192 CN 客户端 | `Data/UI/UI_003.wz/UIToolTip.img/Item/Equip` | 子节点仅 Can/Cannot/Disabled/LookAhead/Star/AddOption/Summary/Job/YellowNumber/Growth/GrowthWedding，**无突破节点** |
| TMS282.5 | `Data/UI/UI_000.wz`，182 个 img 逐个 search_node，9 组关键词（limitBreak/BreakThrough/突破/傷害上限/…） | 仅 2 条：`UIWindowPL2.img/Familiar/@InfoWnd/LimitBreak`（**怪物手册文本控件**，非武器 tooltip）；`abilityTimeLimited`（限时能力，非突破） |
| TMS280 / 197 服务端 | `WZ_JSON_TW/UI/UIToolTip.json`、157 UI JSON、42 String JSON；197 `server197/wz` 全部 100,691 XML | UI tooltip 无突破 canvas；唯一相关是道具说明文字 `String/Consume.img.xml/2614000`「突破上限值 +10,000 / 武器上使用后可以突破伤害上限的神秘宝石」与武器道具数据 `<int name="limitBreak">`822 处（数据属性非 UI） |

IDA 补充：`MapleStoryT.i64`（TMS 符号 IDB）`func_query` LimitBreak/Breakthrough/CUIItemInfo/incALB/CN_Limitbreakthrough 全空；`search_text` 反汇编 `limitBreak` 0 命中；`GetItemProp@CItemInfo`@0xaae510 存在但未直接出现该键。

## 对重画突破行的意义

- **没有原生位图可"取"**——不存在可逐像素还原的素材。唯一的 `LimitBreak` UI 节点是 Familiar 的 TextBlock（font `ms gothic` size 10，color `FF947048`，lt(46,183)/rb(244,202)），属怪物手册，不能当武器 tooltip 素材。
- 最现实做法：用现有 tooltip 字体体系（`UIToolTip.img/Item/Equip/font/*`、`textIcon/*`）以**文本+色值**重画该行——这与当前实现（locale 文本行）方向一致。若要与参考端逐像素一致，必须先确认用户截图的来源端并拿到字体/颜色规格，再定；**不把参考端截图当本端验收证据**。

## 附：本轮只读取证脚本
`tools/_ida_13339_{probe,search,search2,search3,big5}.py`、`tools/_owz_192_{query,starcheck,tip_compare,tip_tree,tooltip}.py`、`tools/_owz_live_tipcheck.py`、`tools/_owz_tms_breakthrough_tip.py`。全部只读，无 WZ/DB 写入。
