# 装备图标坐标证据（2026-12-06）
280 dump `UI/Enchant.json` JSON 结构化：
- potential/starForce `vector:itemLT`(_x=9,_y=32)、`vector:itemRB`(_x=418,_y=251)
- `item/vector:itemIcon`(_x=166,_y=112)、`item/vector:itemName`(_x=200,_y=155)
原 UIEnchantUnified.cpp draw 画在 `item_lt+(8,8)`=(17,40)，与权威锚点差149px/72px → 图标在窗口外，截图装备槽空。修复后按 itemIcon/itemName 锚点绘制。
