# 技能栏tab左右滑动 + 5/6转点击修复（2026-12-01 18:13）

> 用户截图：6个tab(V红激活/VI灰)，5/6转点击无反应，要求改成左右滑动容纳7组。源码/编译/部署证据，**真机未验**。

## 已部署
统一Rebuild EXITCODE=0，产物 `1e62a451efc97d75da7bf3a7b1baf841a914371edf45c79c4c6c20d5d40bd5dd`，live SHA T+8s一致，备份 `_backup_tabscroll_20261201_181316\`。

## 根因（为什么点击没反应）
- UISkillBook.h:192-196 常量TAB_PLATE_PITCH=34/TAB_SLOT0_CENTER=20；cpp:335/347/574-576 按 `slot_center=20+34*tabid` 线性排布；经典窗175宽(cpp:434-435)。
- tab5中心=190、tab6=224 **超出175窗口**——TwoSpriteButton画在窗口外，UIElement::send_cursor:418 的命中判定永不成立→点击无反应。截图能看到V/VI图标只是UI不裁剪绘制，点击区不可达。
- button_pressed:714-716 的BT_TAB5/6→change_tab分支本身正确；change_tab:1121-1130 已用collect_vskills/collect_hexaskills填5/6转内容——**内容逻辑一行未动**，纯粹是位置问题。

## 实现（滑动viewport）
- .h :217 TAB_VISIBLE_SLOTS=5/:218 TAB_MAX_OFFSET=2/:220-221 tab条带y21..43/:264 tab_scroll_offset/:266 tab_base_pos[7]+6个辅助函数。
- cpp :339-356 load记基准位；:581 draw字形改tab_slot_center(含offset)；:725-726点击、:943/946 TAB键后ensure_tab_visible；:980-1022 send_scroll在tab条带(y21..43,x∈窗宽)分流tab滚动，下滚offset+1 clamp0..2；:1084 change_job/:1191 change_tab接refresh_tab_layout；:1428-1503辅助实现。
- 机制：按钮位置=tab_base_pos-pitch*offset（TwoSpriteButton::set_position同步npos/spos命中区随移）；滑出窗口的页set_active(false)，is_active门控挡误点。
- 现代窗visible_tab_slots=7/offset恒0→布局零回归（蓝军自检抓到"现代窗不该吞滚轮"并修：max=0时不拦截fall through滚技能列表）。
- 三入口：滚轮(光标在tab条)+TAB键自动滚进视口+点击(滚到可见后)。未加左右箭头按钮（资源未允许）。

## 诚实边界
- 真机未验：滑动手感、5/6转点击是否真触发、TAB键联动需当前端截图验收。
- 未加左右箭头，用户若要箭头需另加。
- 并发会话覆盖live exe，验收实时核SHA（本次1e62a451）。未git commit。
