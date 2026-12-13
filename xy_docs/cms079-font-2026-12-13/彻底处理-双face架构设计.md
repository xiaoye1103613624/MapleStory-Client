# 彻底处理：双face按用途绑定字体架构设计（2026-12-13）

## 重大翻案（推翻上一轮"原生全用WZ图片字模"）
两个子代理地址级取证：
- `PcCreateObject::IWzFont` 反汇编 = `CoCreateInstance(IID_IWzFont)`(sub_463670@0x463670)——**IWzFont是运行时COM字体栅格化器**，不是WZ贴图对象。
- 18档 = 字体族(Canvas#Font/Arial/Tahoma/BA)×字号(9/12)，StringPool实测idx8=Tahoma/idx5527=Arial/idx1410=Canvas#Font。
- WZ无任何字模表(仅FontMemo/FontTime 7px数字精灵)。
- 主导模式：**每个UI类OnCreate各自IWzFont(sUOL)到成员槽** + 全局get_basic_font(fType)补充；GetFontByType是Tooltip私有18槽分派器。
- **结论：原生用系统字体运行时栅格化（Arial/Tahoma），本端FreeType方向对；错在"一套face服务全端"，原生是"按UI/用途各自加载字体"。**
- 认账：上一轮我说"原生全是WZ图片字模、没有系统字体概念"是错的。

## 彻底方案：双face按用途绑定（原生思想的精简落地）
### 设计原则
- 保留现有 `Text::Font` 枚举（A11M..A44M）和 794 处调用点**零改**（默认face行为完全不变）。
- 新增"专用face覆盖"通道：Text 可选绑定一个非默认face，装备tooltip显式用点阵face(simsun)，其它UI保持默认face(思源宋体，无授权风险)。
- 这等价原生"每个UI各自加载IWzFont"——只是本端只做2个face(默认+装备专用)，够用且可逆。

### 改动点（行号级）
1. **GraphicsGL.h**：
   - Font结构(:261)不变。
   - 新增 `bool addfont_family(const char* normal, const char* bold, int face_slot)` 或更简单：新增第二套 `Font fonts_alt[NUM_FONTS]` + 第二套face，init时addfont到alt。
   - 新增 `bool use_alt_font = false` 全局开关（drawtext/createlayout按它选 fonts 还是 fonts_alt）——**最简单但全局互斥**，不满足"按UI"。
   - 更好：Text::Layout::Word(:Text.h:72) 和 Text 成员加 `int face_id=0`，GraphicsGL 接口 createlayout/drawtext 加 face_id 参数，按 face_id 选 fonts[id] 或 fonts_alt[id]。旧调用走默认 face_id=0。

2. **配置**：Configuration 加 `font.alt.path.normal/bold`（默认 simsun.ttc 或留空=不启用alt）；FontPathNormal/Bold 恢复默认 sourceHanSerif（撤销simsun全局化）。

3. **装备tooltip**：EquipTooltip 的名称/属性 Text 构造点加"用alt face"标记（新增Text构造重载或 set_face(1)），只装备tooltip用点阵，其它UI不动。

4. **补齐隐藏缺口**（子代理发现）：#e/#n 映射缺 A14/A15/A22(:1113-1123/:1204-1214)、A22/A44无bold档——顺手补齐。

### 工程量与风险
- 中大：GraphicsGL接口加face_id维度波及 createlayout/drawtext/measure/drawtext内部取fonts[word.font]约5处；Text层加face_id成员+构造重载；配置加2键；EquipTooltip若干构造点标记。
- 风险：两套face的wide区图集占用(ATLAS 8192²)要算；face生命期管理；真机逐UI验收。

### 为何这是"彻底"
- 架构上复刻了原生"每UI按用途绑定不同face"的核心思想，不是全局换字体碰运气。
- 默认face保持无授权风险的思源宋体，装备专用face用simsun点阵（本机研究可用；正式分发需评估授权或换开源点阵）。
- 可逐UI迁移：以后任何UI要清晰，加个face标记即可。

## 前置必做（否则改face无效）
- 查窗口/glViewport实际像素比：若渲染分辨率≠窗口分辨率，点阵被插值糊掉——任何face白改。子代理强烈建议先确认。

## 真机未验
全部静态取证+设计；实现后需逐UI真机截图验收。

## 待用户拍板
- 装备专用face用 simsun.ttc（本机清晰但微软授权）还是保持研究用途？
- 是否先做"窗口/glViewport像素比"诊断（前置）？
