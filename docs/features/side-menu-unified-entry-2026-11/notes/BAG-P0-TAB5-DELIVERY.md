# 收纳背包 P0 闪退 + V tab 原生图标 + 6项修复交付（2026-12-01 08:51）

> 用户当前端截图8项问题：P0关闭闪退、tab点击不切换、无翻页/滚动条、不吸附、label偏下、无标签背景、V/VI复用IV图标。全部行号级定位修复，源码+编译证据，真机未验。

## 已部署
统一 Rebuild EXITCODE=0，产物 `4102121f7fc91e63f8b6e1c6c51cfba37593d48a4d328f92bc99db67f0550d7b`，live SHA T+8s 一致，备份 `_backup_p0uaf_20261201_085104\`。

## P0 关闭闪退（双层 UAF 根治）
- 一层根因：button_pressed 栈内 `UI::get().remove(TYPE)` → UIStateGame::remove:1277 `element.reset()` 析构自身 → 回卷 UIElement.cpp:413/436 遍历 buttons 写已释放节点 → 0xc0000409(ucrtbase fastfail)。
- 二层根因（集成时发现）：修成 update 内 remove 后，UIStateGame::update:254 range-for 遍历 elementorder，update 内 remove 摘当前节点 → ++it 失效 → 二次 UAF。
- 修复：
  1. UIBagWindow.h:96-112 pending_close 标志；cpp:307-319 ESC / :326-331 BT_CLOSE 只置标志；cpp:250-269 update 末尾脱离 send_cursor 栈后 remove（全文件 remove 执行点唯一）。
  2. UIStateGame.cpp:255-276 update 改 `std::vector<Type> snapshot(elementorder.begin(),end)` 遍历快照（:21 加 <vector>），回调中 remove 不影响迭代；其余6处 elementorder 遍历逐处核过无同类风险。

## 其余修复
- tab点击切换：UIBagWindow.cpp:333-351 BT_TAB0..4 → kind=id-BT_TAB0 + page=0 + rebuild_icons + request_open。
- 翻页：cpp:353-378 BT_PAGE_UP/DOWN 生效，page 夹取[0,pages-1] + rebuild_icons（分页替代滚动条，未加 Slider 成员）。BT_SORT/BT_MERGE 按钮建了未动（无协议口径，未臆造）。
- 吸附装备窗右侧：cpp:123-141 `anchor_right_of_box(UIEquipInventory)`，未开退回居中；include UIEquipInventory.h。
- label 对齐：cpp:214-217 y 28→26（plate y=24 高18/19，A11M 字高约12）。
- V tab 原生图标：从192 UI_004.wz 跨key导入 enabled/5(25×20)+disabled/5(25×18) 到 live `Data/UI/Tab5.img`（935B，batch_convert_key verify 通过）；UISkillBook.cpp:270-336 tabid==5 用 `nl::nx::UI.resolve("Tab5.img/Skill/main/Tab/enabled/5")` 加载真图标（注意 [] 不拆斜杠，必须 resolve），无效兜底4+LOG_WARN；VI(tabid==6) 无源（192无/6、TMS像素外置_Canvas读1×1）继续兜底4，注释写明。尺寸差异由 draw 动态居中消化（cpp:539-557）。

## 诚实边界
- 未真机点测：P0 关闭不闪退、tab切换/翻页、吸附位置、V tab 真图标渲染，待用户当前端截图验收。
- 6转技能伤害/buff、6转 tab 真图标（VI无源）仍为已知边界。
- 并发会话多次覆盖 live exe，验收时实时核 SHA（本次部署后 4102121f）。
- 未 git commit。
