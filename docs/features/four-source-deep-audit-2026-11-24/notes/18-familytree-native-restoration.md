# 家族树按 Angel 083 原生复原（2026-11-25）

## 用户要求
"都需要处理，另外学员总人数需要在白色框内水平居中显示"——指 audit 列出的 4 项未复原（树形布局/铭牌/翻页/断绝晚辈包）+ 白框人数居中。

## 三端证据（audit-tree-layout，Angel v83 唯一权威，095/192 符号交叉不可用）
- **11 槽位坐标** dword_BE2778（IDA py_eval 实读）+ `_FindItemByPoint@0x80acd3` 每格 133×34：
  slot0 leader(222,40) / slot1-3 senior链(222,94/146/198) / slot4(365,198) / slot5-6 junior空位(80,250)(365,250) / slot7-10 superjunior(13/148/297/432,302)。PIL 实图 backgrnd.png(578×386) 逐框验证一致。
- **selected** 139×40，盖选中槽 (x-3,y-3)（`_DrawChartItem@0x80b202-0x80b2f8`）。
- **PlateLeader** 2帧134×36（slot0 专用），**PlateOthers** 2帧133×34（其余10格）；online 选第1帧（`_DrawChartItem@0x80aee2` sub_416821）。文字另画：名字 y+5、等级 y+20。
- **翻页** Angel `CUIFamily::OnButtonClicked@0x8091d2` case 0x7D1/0x7D2 = 本地 page±1 取模重绘，**完全不发包**——当前端 BtLeft/Right 重发 pedigree 请求是错的。
- **断绝双路径** Angel `_UnregisterCharacter@0x80b7cc`：断长辈=`COoutPacket(149/0x95)`空包；断晚辈=`COutPacket(148/0x94)+Encode4(cid)`。s9 `FamilySeparateHandler.java:43` 注释坐实"0x95 不发 id（只有一个 senior）"。当前端三处 UI 全用 SeniorPacket(带cid) → 断长辈发错包。

## 一次性修复（点到面，全在工作树）
| # | 项 | file:line |
|---|---|---|
| 1 | 白框人数水平居中：CENTER 对齐画在白框 x24-104 中心 x=64 | `UIFamilyTree.cpp:24`（Text 构造 CENTER）、`:145`（draw 64,38） |
| 2 | 11 槽位树形布局（替代 12 行文本列表）：SLOT_POS[11] 常量表 + set_chart 按到达序填槽 + draw 按槽画 | `UIFamilyTree.h:56-58`、`UIFamilyTree.cpp:21-34`(SLOT_POS)、`:89-135`(set_chart)、`:137-178`(draw) |
| 3 | PlateLeader/PlateOthers 铭牌加载+绘制（online 选帧） | `UIFamilyTree.h:65-66`、`UIFamilyTree.cpp:66-76`(加载)、`:156-160`(绘制) |
| 4 | selected 高亮按槽位 (slot-3) 盖 | `UIFamilyTree.cpp:162-163` |
| 5 | send_cursor 按 133×34 逐格 PtInRect 命中 | `UIFamilyTree.cpp:185-199` |
| 6 | BtLeft/BtRight 本地翻页不发包 | `UIFamilyTree.cpp:352-360` |
| 7 | 断绝包方向：dispatch_separate 按 senior_id 判方向（长辈0x95空/晚辈0x94带cid） | `UIFamilyTree.h:47`、`UIFamilyTree.cpp:273-289`、三处调用 `:230/:241/:317` |
| 8 | locale familytree.add_junior | zh/en ini |

**编译**：`tools/build_smoke.bat` EXITCODE=0 / GATE OK（中途 2 个编译错误已修：const Texture& + lambda 捕获 this）。live 实时核对 SHA `9e48e63aec7fdc96d2db2d12f0e2322c71d8f6d4aada377acf2f7d89c8b5b8bd`。

## 真机状态（诚实）
**未验成**。多次起端均卡在 patch 阶段（Responding=False、内存 11GB、init_debug 停在 patch:ok）。做 A/B 决定性验证：**换回改动前的旧 exe 同样卡死** → 启动卡死是环境/资源问题，与树形代码无关（树形代码要进图后按键才跑）。已恢复 live 到含全部修复的 9e48e63a。
- 注：此前 pedigree 发包修复（`pedigree-count-VERIFIED.png` 白框显示 1）已真机验证过，那次环境正常。这轮环境退化非代码引起。

## 剩余未复原（如实标注，未在本次范围）
- 原生 11 格是图形化树 + 连线，当前用文本名+等级画在槽位框内（连线烘焙在 backgrnd）。若要求名字/等级字号位置逐像素对齐需真机细调。
- 颜色 RGB 精确值 unresolved（IDA get_basic_font fType 6/0 只给枚举，未解 WZ 字体 UOL→ARGB）；当前在线 GREEN/离线 BLACK，方向对。
- 翻页单页树形（s9 无 page 字段），page_index 仅重绘占位。
