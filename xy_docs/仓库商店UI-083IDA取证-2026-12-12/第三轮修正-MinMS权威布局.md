# 第三轮修正 — MinMS 权威自绘布局（2026-12-12）

> 用户关键提示："缺失都是自绘的，我需要你把它的 ui 组成正确的样子" + "5 个页签应该显示在右侧" + "minms 有没有"。
> 决定性发现：`E:\project\MinMS\src\client\IO\UITYpes\UIStorage.cpp/.h` 是同源 Journey 客户端的**完整正确自绘实现**，含全部坐标常量，比 IDA 猜坐标可靠。

## 一、为什么前两轮错
- 第一轮：凭 IMG 有素材+猜坐标画页签 `(154+i*28,15)`，盖住米色框；StoreBank 自建原生没有的 BtExit。
- 第二轮：拿不到 IDA 逐项坐标就把页签删了——用户明确这是错的，他要"组成正确样子"不是删。
- 根因：083 IDB 是 stripped，CCtrlTab 内部自绘，IDA 无页签逐项坐标；我一直在猜，没找 MinMS 完整实现。

## 二、MinMS 权威布局（1x WZ 坐标，去掉其 1.3× CHROME_SCALE）
合成目标预览验证：`_xy_test_temp/minms_target.png`（页签右列、按钮各归位、不盖头像框）——与用户"5页签在右侧"一致。

### 控件坐标（UIStorage.h/.cpp MinMS）
- 按钮：EXIT(155,15) GET(155,35) SORT(189,63) PUT(385,15) OUT_COIN(12,295) IN_COIN(242,295)
- 页签右列：x=236+i*44 (i=0..4 → 236/280/324/368/412), y=93；在 PUT 按钮下方、列表上方。
  - 底片：`Item/New/Tab1[i]`(粉选中) / `Tab0[i]`(灰未选中)，34×18
  - 文字：`Trunk/Tab/enabled[i]`(选中) / `disabled[i]`(未选中)，居中叠底片
  - **左列仓库无页签**（MinMS 注释："Left column: flat trunk list (no tabs). Tabs only filter the right"）
- 左仓库列表 x=12,y=102 起 +40 步进 5 行；右背包列表 x=240,y=117 起 +40 步进 4 行
- 选中框 select(162×35) 拉伸到 199×40；空槽画 disabled；金币条是背景烘焙，仅画数值标签

## 三、本轮代码改动（IO/UITypes/UIStorage.h/.cpp）
1. `.h`：新增 tab_plate_idle[5]/tab_plate_selected[5]（Item/New/Tab0/Tab1 底片）。
2. 构造：加载 Item/New Tab0/Tab1；按钮坐标改 MinMS 权威 6 颗（EXIT 用 BtExit 贴图替换系统 X）。
3. draw：页签用底片+文字画在右列 (236+i*44,93)，激活态粉色 plate；移除上一轮错误的 (240+i*27,10)。

## 四、验证
| 项 | 结果 |
| --- | --- |
| 构建 MSBuild Release x64 | EXITCODE=0，error C/LNK=0 |
| 目标预览 | `_xy_test_temp/minms_target.png`（视觉正确，作为本轮基准） |
| 部署 | 备份 `MapleStory.exe.bak-warehouse3-20261212` 后原子替换 |
| SHA 闭环 | live `e7a698a47bbe1769cee0673aa6bdd1d591d301bc9d3b1e8464c8c498fdbdfc7f` == 产物 ✅ |

## 五、真机未验 + 待用户确认
- 未开客户端点测；请以真机截图验证页签右列/按钮位置/列表对齐。
- StoreBank 本轮未动（沿用上一轮 GetAll(154,35)、去自建 BtExit）；若真机仍有偏差，MinMS 无 StoreBank 实现，需另找权威。
- 回滚备份链：`bak-warehouse3`(e7a698a4前一版 bak-warehouse2=72e84974) / `bak-warehouse-20261212-222013`(f30ddd3c)。
