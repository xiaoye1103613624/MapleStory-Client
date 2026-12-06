# 弓矢/飞镖飞行体移植交付（2026-11-30 17:42）

> 用户截图给55个id，要求排查当前端并完整移植（图标+攻击飞行体bullet）。全部为资源节点实证，未真机点测。

## 排查结果（tools/_probe_arrow_ids.py，get_detail逐id下钻）
- 083 live 55个id：完整(icon+bullet) 29个；有图标无bullet 12个；完全不存在 14个。
- 用户"只移图标不行、还有飞行体"完全正确——BulletData.cpp:26-32 飞行体=`Consume/<prefix>.img/<id>/bullet`，与图标同节点。

## 已完成（本次部署）
- **12个飞行体移植**：从192 Consume_000.wz（唯一有效飞行体源；TMS282全是1x1空壳不可用）copy bullet 子树到083。
  - 飞镖：2070019/20/21/23/24/25
  - 弓矢：2060008/09/10/11/2061009/2061008（2061008还从192补了真icon）
- orange-wz跨key（零IV→GMS TSPHKw==）：create_img_file + copy_paste_nodes + save_as，probe 12/12 真PNG（如2070019 bullet帧62×64）。
- 合并进 live 0206.img/0207.img（保留原有道具，抽查2070000/05/18 icon+bullet未丢），原子替换+SHA16匹配。
- live 0206.img=`d0c4a48d…`、0207.img=`c7bee0be…`，备份 `_bak_arrow_20261130_174210\`。

## 未做/边界（诚实）
- **DXT5 2项**：2060015/2060017 的192 bullet是DXT5（083不支持），且083无icon——放弃移植（需格式转换，暂无价值）。
- **无源5项**：2070014/2070027/2070028/2060007 三端全无资源；2070022仅083有图标、192无节点。这些无法移植。
- **1x1空壳项**：2070026（白金飞镖）/2070029（魔镖）192/TMS282都是1x1占位，无法作为有效图标源；String里有名字但无像素。
- **String中文名**：2070026/2070029/2061008 在083 String/Consume.img有名字，其余缺失id无名字（显示id）。
- **真机未点测**：飞行体是否正常显示/飞行/命中，未验证。
- 本次只改资源未改exe；live exe当前 `cddf278c…`（并发会话产物）。

## 工具/方法沉淀
- get_detail 逐id下钻有效；get_tree/search_by_keyword 对 Consume.img 子节点维度不工作。
- 192 bullet=LISTProperty+数字帧CANVAS+每帧VECTOR origin，与 BulletData::get_animation() 兼容；帧必须ARGB4444/8888，DXT5不行。
- 跨img合并时源/目标节点层级不同：port img有`0207.img/`包装层，live img顶层直接是道具节点——copy_paste路径要对应调整。
