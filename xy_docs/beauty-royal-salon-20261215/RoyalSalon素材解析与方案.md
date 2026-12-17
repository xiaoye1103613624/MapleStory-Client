# 皇家美容院 RoyalSalon.img —— 素材解析 + 整窗预览 + 方案（2026-12-15）

日期：2026-12-15 · 分支：feature/dev_0.0.1 · 状态：**解析完成，待用户拍板语义对齐**
用户指令："摒弃上次重绘，改用 E:\MXD\扩展改动\GMS083_皇家美容院_UI素材分享包\Data\UI 素材实现图2效果，
排版按 backgrnd 那个（图1 4行5列）"。

## 一、素材包解析（orange-wz HTTP 直调，GMS key + TSPHKw==）
- 文件：`RoyalSalon.img`（164959 B），GMS 低版本格式，94 张 CANVAS 全部导出。
- **backgrnd 593×600**：整窗底图，**4行×5列槽位框已烘焙在图里**（就是图1排版）+ 金字"皇家美容院"标题 + 红分隔线 + 右上搜索框。
- **Config**（坐标权威，左上角原点）：
  - window(593,600)、gridStart(9,49)、gridStep(116,128)、gridCols=5、gridRows=4 → **一屏 20 槽**。
  - slot.size(110,125)、slot.avatarFoot(60,78)、slot.name(5,87)、slot.apply(25,105,60×17)、slot.previewSize(109,84)。
  - 2 个 tab：tabFace(5,23)+tabHair(39,23)，各 34×19。**Tab 的 0=脸型、1=发型，enabled=选中**（Guide:3）。
  - 页脚：count(12,565)、page(261,565)、previous(196,566)、next(339,566)、outfit(500,568)。
  - 搜索框 search(371,24,210×16)、关闭 close(574,4,15×15)、确认框 notice(164,242,266×116)。
- **Txt 文案模板**（UTF-8 正确读出）：title=皇家美容院、findHair=发型名称/ID、findFace=脸型名称/ID、
  askHair/askFace=确定要应用...、cost=将消耗1张皇家理发券、count=共{0}款、page=第{0}/{1}页。
- 按钮：BtApplyHair/BtApplyFace（应用，60×17，黄绿"应用发型"）、BtOff/BtOn（81×18）、
  BtPrev/BtNext（46×18）、BtOK2/BtCancel2（47×19）、BtClose（12×12）。
- Preview/Hair、Preview/Face（593×600）、Preview/Confirm（266×116）——参考排版示意。
- Guide:6 明确"只含素材，打开窗口/搜索翻页/人物预览/应用造型需客户端+服务端逻辑"。

## 二、整窗合成预览（部署前自检，已做）
- `_xy_test_temp/royal-salon-20261215/royal_preview.png`：用真实素材 + Config 坐标合成，
  5×4 槽位 + 占位头像 + 应用按钮 + 脸型/发型 tab + 页脚，视觉与图1/图2一致。**先预览再实现，避免重演未检查就部署**。

## 三、与当前代码的语义差异（必须用户拍板，不臆造）
| 维度 | 当前代码 | RoyalSalon 素材包 |
| --- | --- | --- |
| tab | 3 个：发型/脸型/皮肤 | **2 个：脸型(0)/发型(1)**，无皮肤 tab |
| 槽位/屏 | 5列×3行=15（60槽配置化滚动） | **5列×4行=20**（一屏20，翻页 previous/next） |
| 窗口尺寸 | 600×500 | **593×600** |
| 业务 | save/apply/delete + 解锁道具5920000 | 应用造型+搜索+翻页+理发券，"收藏/应用"语义 |
| 页脚 | 无 | count/page/prev/next/outfit |
| 槽位底图 | 代码单独画 slot 卡 | **烘焙在 backgrnd 里** |

### 待拍板（三选一）
1. **完全按 RoyalSalon 素材包**：改代码为 2 tab（脸型/发型）、20 槽/屏翻页、593×600、页脚/搜索/理发券文案；
   协议 DATA 从 60 槽改为 20/页（或保留 60 容量但一屏 20 翻页）。工作量大，但最贴素材包。
2. **保留当前业务语义（3 tab/60槽），只换视觉**：用 RoyalSalon 的 backgrnd 当窗框（拉伸到代码尺寸）、
   tab 只取脸型/发型两态（皮肤 tab 另找素材或隐藏）、按钮用 BtApplyHair/Face、槽位底图烘焙在背景需代码改布局为 5×4。
   中等改动，但皮肤 tab 无对应素材。
3. **仅换窗口/按钮/tab 视觉，布局维持 5×3**：backgrnd 拉伸、tab 2 态复用，槽位仍代码画——视觉半套。

## 四、不变的部分（无论哪种方案）
- 角色/人偶/下拉框不重绘（用现成素材/逻辑，用户多次强调）。
- 协议 opcode 0x174、服务端 BeautyHandler/BeautyStorage、5920000 道具（已注入）、
  count-byte 错位修复、容量配置化——除非用户拍板改槽数，否则不动。

## 五、产物
- 94 张 PNG：`_xy_test_temp/royal-salon-20261215/png/`（临时，真机通过后整理进 docs/features）。
- 节点树：`tree.txt`；Config/Txt/Guide：本文件 §一；整窗预览：`royal_preview.png`。
