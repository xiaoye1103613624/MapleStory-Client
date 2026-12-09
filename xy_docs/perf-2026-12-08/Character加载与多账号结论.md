# Character按需加载与多账号角色关系（2026-12-08）· 只读取证

## 用户追问
"Character按需加载影响不同账号的角色加载吗？如果账号角色很多有没有必要？"

## 结论（行号级铁证）
### 1. Character根整个进程只加载一次，不是每角色加载
- `ImgSource.cpp:40` `static std::set<std::string> s_loaded` 进程唯一全局去重
- `ImgSource.cpp:857` ensure() 内 `lock_guard`；`:873-874` `if (s_loaded.count(phys)) return`
- `ensure_char_select()`(274-294) 对 Character/Item/Morph/TamingMob 四根各 ensure 一次，**非按角色调用**
- `load_standard()`(448-459) 整根 gather+open_merge 一次性；gather(347-385) 只有Map剪枝，Character全量.img(Weapon/TamingMob)全读=4.5G由来
- `close()`(921-951) 才 clear，后端不支持卸载已加载根

### 2. 多角色共用同一份Character根，按itemid索引不按角色
- `LoginParser.cpp:236-270` parse_look 只读itemid数据不加载图片
- `UICharSelect.cpp:471-475` 每角色一个CharLook实例
- `CharLook.h:108` `static BodyDrawInfo drawinfo` 全角色共享；CharLook.cpp:751-754 static缓存按id去重
- `Clothing.cpp:84-86` `nl::nx::Character["0"+itemid+".img"]` 严格按itemid取节点，与角色无关
- `BodyDrawInfo.cpp:30-33` 只读固定00002000/00012000骨架，全账号共用
⇒ 角色再多也只load一次Character根。

### 3. 收益与角色数量无关（直接回答用户）
- 走"全局只加载一次"分支，22.8s是**常数成本**，角色数1→N不会乘N。
- 按需加载价值=消除首次22.8s对启动/登录的阻塞**这一次性收益**，与账号下角色数无关。
- **"角色多不是做按需加载的理由"**；唯一理由是首次22.8s是否可接受。

### 4. "只加载选中角色子集"技术可行但风险中高
- 可行：itemid命名天然支持；已有Mob/Npc按当前图itemid聚合先例(ImgSource.cpp:690,783)
- 风险：①改ensure整根bind为按itemid聚合，覆盖ImgSource/BodyDrawInfo/CharLook/CharEquips/Clothing；②选角界面显示所有角色(UICharSelect.cpp:471-475逐帧draw)，只装选中角色需切换时动态补装，应按**全部角色itemid并集**聚合；③node悬垂风险(后端不卸载，重绑全局根会悬垂，对照Map002的0xc0000374)；④hair/face/skin/morph/tamingmob兜底img须纳入子集
- 收益上限=省22.8s里未被用到的img部分，仅当Character根4.5G极庞大时才划算，属"优化首次加载"非"服务多角色"

## 建议
- 若用户_PIA_首次22.8s可接受 → 不做，避免中高风险改加载架构。
- 若要做 → 按"全部角色itemid并集"聚合(不是单角色)，走完整Plan+真机验选角渲染+防node悬垂。

## 真机未验
全部静态源码行号取证；perf文档数字(22.8s/4.5G)采信用户背景，本会话未独立复核。
