# Layout QA — EnchantUnified/potential 面板 / v1（2026-12-07）

## 权威来源
280 dump `UI/Enchant.json` + live `Enchant.img/potential`（orange-wz GMS 实测，控件均真 canvas）。
背景 418×720；origin=(-10,-585)。

## Layout Contract
```yaml
layout:
  scale: 1x
  bg: { id: potential/backgrnd, size: [418,720] }
  content_regions:
    - { name: equip_slot, rect: [9,32,409,219] }       # itemLT(9,32)→itemRB(418,251)
    - { name: equip_name_bar, rect: [155,178,108,30] }  # 背景烘焙横条
    - { name: stat_box, rect: [105,347,200,60] }        # vector:statL(105,347)
    - { name: atk_pow, rect: [209,409,180,20] }         # vector:atkPow(209,409)
    - { name: cost_area, rect: [20,472,380,101] }       # costName(203,472)→costInvenRB(400,573)
    - { name: prob_area, rect: [150,595,118,20] }       # vector:wz2Prob(209,595)
  overlays:
    - { id: equip_icon, anchor: [166,112], hint: item/vector:itemIcon, scale: itemIconScale=2 }
    - { id: equip_name, anchor: [200,155], hint: item/vector:itemName, font: 黑體14 bold white }
    - { id: stat_text, anchor: [105,347], font: MD摩利斯9 12 #FFBED0D3 }
    - { id: prob_text, anchor: [209,595], font: MD摩利斯9 12 }
    - { id: confirm1, anchor: [145,660], hint: button:confirm1/normal/0, size: [119,35] }
    - { id: confirm3, anchor: [272,660], hint: button:confirm3/normal/0, size: [121,38] }
    - { id: close, region: title_bar, anchor: right-center }
  sibling_rules:
    - { group: [confirm1, confirm3, confirm100], align: bottom, y: 660, gap: 4 }
  grid: 4
  tol_px: 1
```

## 真机截图问题定性（2026-12-07）
| ID | 控件 | 期望(权威) | 当前(截图/代码) | 判定 |
| --- | --- | --- | --- | --- |
| L1 | 装备图标 | (166,112),itemIconScale=2 | (166,112),无scale | FAIL 尺寸 |
| L2 | 装备名 | (200,155) 黑體14粗白 | (200,155) A13B | 部分 |
| L3 | 确认按钮 | button:confirm1/3 (145/272,660) 真位图 | 自绘"确认" @680 | FAIL |
| L4 | 消耗区 | costItemBox(20,472~400,573) | 未画 | FAIL |
| L5 | 概率区 | wz2Prob(209,595) | 文字@(12,96) | FAIL |
| L6 | 属性区 | statL(105,347)/atkPow(209,409) | 未画 | FAIL |
| L7 | 关闭钮 | 背景无button:close,自绘X | 自绘X | 保持 |
