//////////////////////////////////////////////////////////////////////////////
//	Fyms085 resource abstraction additions Copyright (C) 2026
//	IMG 零转换后端（I2）：把经典独立 .img 目录在内存中解析为 nl::node，
//	不落盘 .nxcache、不写中间 .nx 文件。
//////////////////////////////////////////////////////////////////////////////
#pragma once

#include "IDataSource.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

// 前置声明，避免向包含本头的翻译单元暴露 nlnx 内部头（保持 C++14 兼容）。
namespace nl
{
	class img_file;
}

namespace ms
{
	namespace res
	{
		// 零转换 IMG 数据源：扫描 base 下 16 标准根目录，按需（懒加载）把每个根
		// 的内存 .img 字节经 nl::img_file 解析为 nl::node，并绑定到 RootTable /
		// nl::nx::*。
		//
		// 关键特性：
		//  - 不落盘：直接内存解析，删除 .nxcache 后仍能挂载成功；
		//  - 视图别名：Map 与 Map001 共享同一份 helper 解析结果（零复制）；
		//  - 惰性：init 只记录目录，root(id) 首次访问时才解析该根（per-root 惰性）。
		class ImgSource
		{
		public:
			// 扫描并记录 base 下 16 标准根目录（不解析内容）。
			static Error init(const std::string& base_dir);

			// 2026-11-30 启动优化：后台加载登录背景重根（Map/Map001/Sound）。
			// init() 只同步装 UI+String（登录页主路径 <1s），这 10s 的重根由
			// 后台线程调本方法加载，主线程期间跑转圈动画。重复调用安全。
			static void ensure_heavy_roots();
		// 2026-12-08: 快速登录——独立预载登录必需5img(不绑全局Map树，登录UI不悬垂)。
		static void ensure_login_imgs();

			// 懒加载：确保某根已经解析并绑定（首次访问时触发，重复调用安全）。
			// 2026-12-08: 返回独立登录img的root（Back/Obj子层），未加载则空。
		static nl::node login_imgs_root();

		static void ensure(RootId id);

			// 装载启动未绑的剩余根（选角/进图前调用）。重复调用安全。
			static void ensure_remaining();

			// 登录成功后先装选角所需根（Character/Item/…），进图再 ensure_remaining。
			static void ensure_char_select();

			// 按需装载单张地图到 Map002（避免进图时扫全 Map/ 导致未响应）。
			// 仅供【渲染当前地图】路径使用；会重绑全局 nl::nx::Map002 并淘汰 s_map_files。
			static void ensure_map(int32_t mapid);

			// 【查询专用】返回指定地图 img 的 node（Map/Map<prefix>/<id>.img），
			// 使用与渲染 Map002 完全隔离的独立 file 缓存，绝不重绑全局 nl::nx::Map002、
			// 绝不淘汰 s_map_files。用于世界地图 hover / 手册等读取任意地图 life 的场景：
			// 这些场景若在渲染图之外重绑 Map002，会让渲染持有的 node 悬垂 → 0xC0000374。
			// 返回的 node 只在下一次 ensure_map_query 调用前可靠（查询方须即时拷贝所需文本）。
			static nl::node ensure_map_query(int32_t mapid);

			// 【P-B 按需加载】按当前地图 life 节点聚合加载 Mob/Npc 实体到全局根。
			// 只把本图实际出现的 mobid/npcid 对应 .img 读进聚合 img_file，绑定
			// nl::nx::Mob/Npc，业务访问点（Mob[strid+".img"] 等）无需改动。
			// 安全点：只在换图 Stage::clear() 之后调用（旧图 sprite 已析构），
			// 聚合 file 入有界 LRU（保留最近 ENTITY_KEEP 张），超出销毁最老——
			// 与 load_single_map 的 MAP_KEEP 论证同构，不会让存活 node 悬垂。
			// 特殊节点（SpecialEff.img/0000000.img 等全局引用）始终纳入。
			static void ensure_map_entities(int32_t mapid);

			// 【P-B 图鉴/查询兜底】直读单个实体 .img（Mob/Npc），返回 node。
			// 使用隔离缓存，绝不重绑全局 nl::nx::Mob/Npc（避免当前图渲染 node 悬垂）。
			// 用于怪物手册/商店等访问非当前图实体的查询；返回的 node 只在下一次
			// 同 root 的 ensure_entity_query 调用前可靠，查询方须即时拷贝字段。
			static nl::node ensure_entity_query(const char* rootname, const std::string& key);

			// 释放所有 img_file 实例与目录记录，并清空 RootTable。
			static void close();

			// 后台线程装载开关：SDL 事件只允许主线程泵，后台装载期间
			// 关闭 gather()/ensure_*() 内部的 poll_events（主循环照常泵）。
			static void set_pump_enabled(bool enabled);

			// 后台装载在途标志 setter（close() 竞态防护用，由
			// ResourceService 预热线程在装载任务首尾设置）。
			static void set_bg_loading(bool loading);

			// 内存治理（长跑稳定）：返回各已加载根的最后访问时间（毫秒，相对进程起点）
			// 与常驻根清单，供 ResourceService::sample_memory 诊断基线/冷热分布。
			static std::string memory_diagnostics();

		private:
			// 持久持有 img_file 实例，直到 close()，避免 node 引用的缓冲悬垂。
			// 故本后端不支持“卸载已加载根”——释放即 node 悬垂（架构限制）。
			// 长跑内存稳定靠：① 单图有界 LRU（s_map_files/MAP_KEEP）② 低频根
			// 按需延迟（ensure_remaining 跳过 s_lazy）③ GPU 图集整体有界 + 回收。
			static std::vector<std::unique_ptr<nl::img_file>> s_files;
		// 2026-12-08 快速登录：独立登录5img file（照s_query_files隔离，不重绑全局Map/Map001）。
		static std::unique_ptr<nl::img_file> s_login_imgs_file;
			// 换图单图 file 专用队列（2026-11-04 长跑内存治理）：与标准根分离，
			// 只保留最近 MAP_KEEP 张，超出从最老端销毁——连续换图内存有界。
			// 带 mapid：回城/折返命中近张时直接重绑，不再走磁盘读+解压。
			struct map_slot
			{
				int32_t mapid;
				std::unique_ptr<nl::img_file> file;
			};
			static std::vector<map_slot> s_map_files;
			// 查询专用地图 file 缓存（与世界地图 hover / 手册的 life 查询）。
			// 刻意与 s_map_files / Map002 完全隔离：查询任意地图绝不重绑全局
			// nl::nx::Map002，否则当前地图渲染持有的 node 会因 file 被淘汰而悬垂
			// （node.hpp:62-64 明示 file 删除后 node 失效且 operator bool 检测不出）→
			// 0xc0000374 堆损坏闪退。同一把 s_load_mtx 保护。
			static std::vector<map_slot> s_query_files;
			static constexpr size_t QUERY_MAP_KEEP = 32;

			// P-B：按图聚合的 Mob/Npc 实体 file 缓存（与渲染/查询缓存隔离）。
			// 每项持有一个聚合 img_file（本图 mob+npc 的 .img 合并），随地图切换
			// 走有界 LRU；销毁只发生在换图安全点（旧图 sprite 已析构）。
			struct entity_slot
			{
				int32_t mapid;
				std::unique_ptr<nl::img_file> mob_file;
				std::unique_ptr<nl::img_file> npc_file;
			};
			static std::vector<entity_slot> s_entity_files;
			static constexpr size_t ENTITY_KEEP = 3;

			// P-B 查询兜底：per-root 的独立 img_file 缓存（只读单 .img，不重绑全局根）。
			struct query_entity_slot
			{
				std::string key;
				std::unique_ptr<nl::img_file> file;
			};
			static std::map<std::string, std::vector<query_entity_slot>> s_query_entity_files;
			static constexpr size_t QUERY_ENTITY_KEEP = 64;
			// 标准根名 -> 目录路径（字符串，避免头暴露 filesystem）。
			static std::map<std::string, std::string> s_dirs;
			// 已加载的物理根标识（标准根名；Map 的 helper 标识为 "Map"，地图标识为 "Map002"）。
			static std::set<std::string> s_loaded;
			// 当前已绑进 Map002 的 mapid（换图时重绑）。
			static int32_t s_bound_mapid;
			// 消息泵开关（见 set_pump_enabled）。
			static std::atomic<bool> s_pump_enabled;

			// 装载互斥（2026-11-04 并行预热改造）：ensure_remaining 改由后台
			// 线程跑后，主线程的 ensure()/ensure_map() 与之并发。s_loaded/
			// s_files/RootTable 都是裸容器，判重必须与解析绑定同罩在锁内，
			// 否则双线程各看见"未加载"就各解析一遍、双绑同一根。锁粒度=
			// 单根解析（最长秒级），主线程在淡入黑场里等，不构成可见卡顿。
			static std::mutex s_load_mtx;
			// 后台装载在途标志：close()（退出/切后端）先等它落定再清表，
			// 防 detached 线程正在写 s_files 时被主线程 clear（UB）。
			static std::atomic<bool> s_bg_loading;

			// 低频根：prewarm（ensure_remaining）跳过，首次 ensure() 访问时再加载。
			// 这些根（Effect/Etc/Quest/Reactor）不参与登录/选角/进图即时依赖，
			// 延后可降低启动与预热的内存/CPU 峰值，被实际用到时再按需装载。
			static bool is_lazy(RootId id);
			// 每根最后访问时间（相对进程起点的毫秒），用于冷热分布诊断。
			// 注：本后端不卸载已加载根（释放=node 悬垂），该表仅观测、不驱逐。
			static std::map<int, long long> s_last_access;

			// 递归收集目录下所有 .img 字节，relpath 相对 dir。
			static std::vector<std::pair<std::string, std::vector<char>>> gather(const std::string& dir);

			static void load_standard(const std::string& name, RootId id);
			static void load_map_helpers(const std::string& mapdir);
			static void load_map_maps(const std::string& mapdir);
			static void load_single_map(int32_t mapid);
		};
	}
}
