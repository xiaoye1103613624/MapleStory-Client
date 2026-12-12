//////////////////////////////////////////////////////////////////////////////////
// UIBattleStats 实现 — 见 UIBattleStats.h 契约。
// 资源：UI/UIWindow4_battlestats.img/battleStats/{main,mini}（192 原生，GMS key）。
//////////////////////////////////////////////////////////////////////////////////
#include "UIBattleStats.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/BattleStatsPackets.h"
#include "../../Util/Locale.h"
#include "../../MapleStory.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 中文文案兜底：Locale 缺键时返回给定中文（避免回显 key）。
		std::string cn(const char* key, const char* fallback)
		{
			std::string s = Locale::text(key);
			return s == key ? std::string(fallback) : s;
		}

		int64_t now_ms()
		{
			return std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		std::string fmt_duration(int64_t ms)
		{
			if (ms < 0) ms = 0;
			const int64_t total_sec = ms / 1000;
			const int64_t h = total_sec / 3600;
			const int64_t m = (total_sec % 3600) / 60;
			const int64_t s = total_sec % 60;
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld",
				static_cast<long long>(h), static_cast<long long>(m), static_cast<long long>(s));
			return std::string(buf);
		}
	}

	UIBattleStats::UIBattleStats()
	{
		dimension = Point<int16_t>(MAIN_W, MAIN_H);
		load_assets();

		// 命中区按原生按钮 id 注册；UIElement::send_cursor 统一驱动状态机与 button_pressed。
		// 坐标以 main 981×615 为基准（mini 模式沿用同一命中区，只缩小绘制）。
		const uint16_t ids[] = { BtClose, BtMini, BtHelp, BtStart, BtEnd, BtLeft, BtRight };
		for (uint16_t id : ids)
		{
			Point<int16_t> pos;
			Point<int16_t> dim(20, 20);
			switch (id)
			{
			case BtClose: pos = Point<int16_t>(MAIN_W - 40, 6); break;
			case BtMini:  pos = Point<int16_t>(MAIN_W - 66, 6); break;
			case BtHelp:  pos = Point<int16_t>(MAIN_W - 92, 6); break;
			case BtStart: pos = Point<int16_t>(MAIN_W - 200, MAIN_H - 60); dim = Point<int16_t>(170, 44); break;
			case BtEnd:   pos = Point<int16_t>(MAIN_W - 380, MAIN_H - 60); dim = Point<int16_t>(170, 44); break;
			case BtLeft:  pos = Point<int16_t>(20, MAIN_H - 60); break;
			case BtRight: pos = Point<int16_t>(48, MAIN_H - 60); break;
			default: break;
			}
			buttons[id] = std::make_unique<AreaButton>(pos, dim);
		}

		title_text = Text(Text::Font::A13B, Text::Alignment::LEFT,
			Color::Name::YELLOW, cn("battlestats.title", "战斗统计数据"));
		empty_text = Text(Text::Font::A11M, Text::Alignment::CENTER,
			Color::Name::DARKGREY, cn("battlestats.empty", "暂无统计数据，点击开始测定"));

		center_if_position_unset(Point<int16_t>(MAIN_W, MAIN_H));
		rebuild_rows();

		// 打开面板：请求开始/继续（bOn=1，非新建），服务端回许可 + 快照。
		send_request(true, false, false);
		local_start_ms = now_ms();
		LOG(LOG_INFO, "UIBattleStats: open, request 0x3BC on, assets=" << (has_assets ? 1 : 0));
	}

	void UIBattleStats::load_assets()
	{
		if (assets_loaded)
			return;
		assets_loaded = true;

#ifdef USE_NX
		// 独立 img（不碰 live UIWindow4.img 的 equip192 结构）。
		nl::node root = nl::nx::UI["UIWindow4_battlestats.img"]["battleStats"];
		if (!root)
			root = nl::nx::UI["UIWindow4.img"]["battleStats"]; // 兼容未来合并进主 img

		if (!root)
		{
			LOG(LOG_WARNING, "UIBattleStats: battleStats root missing, pure-color fallback");
			return;
		}

		auto tex = [](Texture& out, nl::node n) -> bool {
			if (!n || n.data_type() != nl::node::type::bitmap)
				return false;
			out = Texture(n);
			return out ? true : false;
		};
		tex(bg_main, root["main"]["backgrnd"]);
		tex(bg_main2, root["main"]["backgrnd2"]);
		tex(bg_mini, root["mini"]["backgrnd"]);
		has_assets = bg_main || bg_mini;
		LOG(LOG_INFO, "UIBattleStats assets: main=" << (bg_main ? 1 : 0)
			<< " main2=" << (bg_main2 ? 1 : 0) << " mini=" << (bg_mini ? 1 : 0));
#endif
	}

	void UIBattleStats::draw(float inter) const
	{
		const float fade = fade_alpha();
		const Point<int16_t> org = position;
		const DrawArgument base(org);

		if (mode == Mode::Main)
		{
			if (bg_main) bg_main.draw(base + fade);
			if (bg_main2) bg_main2.draw(base + fade);
		}
		else
		{
			// mini：优先真 mini 背景；缺失时把 main 按 211×182 缩放降级。
			if (bg_mini)
				bg_mini.draw(base + fade);
			else if (bg_main)
				bg_main.draw(DrawArgument(org, 211.0f / MAIN_W, 182.0f / MAIN_H) + fade);
		}

		title_text.draw(DrawArgument(org + Point<int16_t>(30, 8)) + fade);

		// 四个核心字段（原生烘焙在背景上；这里叠加动态数值保证实时可见）。
		const BattleStats& data = BattleStats::get();
		const std::vector<BattleStats::Entry> snap = data.snapshot();
		BattleStats::Entry self;
		if (!snap.empty())
			self = snap.front();

		int64_t dur = self.duration_ms;
		if (dur <= 0 && data.is_running())
			dur = now_ms() - local_start_ms; // 本地计时兜底

		const BattleStats::Detail detail = data.detail_snapshot();
		// 顶部概况栏：原生 3 列网格（像素实测 backgrnd2，958×571）：
		//   左列 x=17  y=65/85/106：战斗时间 / 击杀怪物 / 累计金币
		//   中列 x=282 y=75/95     ：总计伤害 / 平均伤害
		//   右列 x=565 y=75/95     ：获得经验值 / 平均经验值
		// 标签文字已烘焙在背景；这里只叠加动态数值（对齐到各列右侧），避免与烘焙标签重影。
		if (mode == Mode::Main)
		{
			const Text::Font font = Text::Font::A11B;
			const int16_t col_x[3] = { 17, 282, 565 };
			const int16_t col_w[3] = { 250, 265, 200 };
			// 每列 (y, value)：与实测行中心对齐
			struct Field { int16_t y; const char* key; const char* fallback; std::string value; };
			const Field left[] = {
				{ 65, "battlestats.duration", "战斗时间", fmt_duration(dur) },
				{ 85, "battlestats.kills", "击杀怪物", fmt_num(self.kills) },
				{ 106, "battlestats.meso", "累计金币", fmt_num(self.meso) }
			};
			const Field mid[] = {
				{ 75, "battlestats.totaldamage", "总计伤害", fmt_num(self.damage) },
				{ 95, "battlestats.avgdamage", "平均伤害", fmt_num(self.kills ? self.damage / self.kills : 0) }
			};
			const Field right[] = {
				{ 75, "battlestats.exp", "获得经验值", fmt_num(self.exp) },
				{ 95, "battlestats.avgexp", "平均经验值", fmt_num(self.kills ? self.exp / self.kills : 0) }
			};
			auto draw_fields = [&](const Field* fields, int count, int col) {
				for (int i = 0; i < count; ++i)
				{
					Text val(font, Text::Alignment::RIGHT, Color::Name::YELLOW, fields[i].value);
					val.draw(DrawArgument(org + Point<int16_t>(col_x[col] + col_w[col],
						static_cast<int16_t>(fields[i].y - 6))) + fade);
				}
			};
			draw_fields(left, 3, 0);
			draw_fields(mid, 2, 1);
			draw_fields(right, 2, 2);
		}
		else
		{
			// mini 211×182：原生为 战斗时间/总计伤害/击杀/经验，竖排 4 行（mini 空间小，按 mini 背景烘焙位置）。
			const Text::Font font = Text::Font::A11B;
			const std::string mlabels[] = {
				cn("battlestats.duration", "战斗时间"),
				cn("battlestats.totaldamage", "总计伤害"),
				cn("battlestats.kills", "击杀怪物"),
				cn("battlestats.exp", "获得经验值")
			};
			const std::string mvalues[] = {
				fmt_duration(dur), fmt_num(self.damage), fmt_num(self.kills), fmt_num(self.exp)
			};
			for (int i = 0; i < 4; ++i)
			{
				Text val(font, Text::Alignment::RIGHT, Color::Name::YELLOW, mvalues[i]);
				val.draw(DrawArgument(org + Point<int16_t>(16 + 150,
					static_cast<int16_t>(40 + i * 18 - 6))) + fade);
			}
			(void)mlabels; // 标签已烘焙在 mini 背景
		}

		// main 模式：192 原生「技能详细信息」表。
		// 表头/8 行标签烘焙在 backgrnd2；这里取 DamageRank 的逐技能数据填充 5 列 × 8 维度。
		if (mode == Mode::Main)
		{
			auto skills = DamageRank::get().snapshot_skills();
			sort_skills(skills);
			if (skills.empty())
			{
				empty_text.draw(DrawArgument(org + Point<int16_t>(MAIN_W / 2, ROW_Y + 40)) + fade);
			}
			else
			{
				// 每个技能一列，最多 DETAIL_COLS 列（配合 button:Left/Right 翻页）。
				const size_t col_begin = static_cast<size_t>(page) * DETAIL_COLS;
				for (int c = 0; c < DETAIL_COLS; ++c)
				{
					const size_t idx = col_begin + static_cast<size_t>(c);
					if (idx >= skills.size())
						break;
					const DamageRank::SkillEntry& s = skills[idx];
					const uint64_t avg1s = s.count > 0 ? s.total_damage / static_cast<uint64_t>(s.count) : 0;
					const uint64_t avg1sec = self.duration_ms > 0
						? s.total_damage / static_cast<uint64_t>(std::max<int64_t>(1, self.duration_ms / 1000))
						: 0;
					const uint64_t share = self.damage > 0 ? s.total_damage * 100 / self.damage : 0;
					// 8 维度：累积伤害 / 伤害占有率 / 平均伤害(1秒) / 使用次数 /
					//         平均伤害(1次) / 攻击次数 / 最大伤害(1击) / 最小伤害(1击)
					const std::string cells[DETAIL_ROWS] = {
						fmt_num(s.total_damage),
						std::to_string(share) + "%",
						fmt_num(avg1sec),
						fmt_num(static_cast<uint64_t>(s.count)),
						fmt_num(avg1s),
						fmt_num(static_cast<uint64_t>(s.count)),
						fmt_num(s.max_damage),
						fmt_num(s.min_damage)
					};
					const int16_t cx = DETAIL_COL_X + static_cast<int16_t>(c * DETAIL_COL_W);
					for (int r = 0; r < DETAIL_ROWS; ++r)
					{
						Text cell(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, cells[r]);
						cell.draw(DrawArgument(org + Point<int16_t>(cx, DETAIL_ROW_Y + static_cast<int16_t>(r * DETAIL_ROW_H))) + fade);
					}
					// 技能名画在蓝色表头区（实测 y=161..218，中心约 190）内。
					Text sname(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::YELLOW, s.skill_name);
					sname.draw(DrawArgument(org + Point<int16_t>(cx, 190 - 6)) + fade);
				}

				// 192 全维度扩展区（6 维计数）绘制在表格下方空余处。
				const std::string dlabels[] = {
					cn("battlestats.summon", "召唤伤"),
					cn("battlestats.crit", "暴击"),
					cn("battlestats.miss", "MISS"),
					cn("battlestats.hittaken", "被击"),
					cn("battlestats.aggro", "仇恨"),
					cn("battlestats.potion", "药水")
				};
				const std::string dvalues[] = {
					fmt_num(detail.summon_damage),
					fmt_num(detail.crit_count),
					fmt_num(detail.miss_count),
					fmt_num(detail.hit_taken),
					fmt_num(detail.aggro_damage),
					"-"  // 药水量：显式预留，服务端恒 0，UI 占位
				};
				// 6 维区：1 行 × 6 列紧凑条，放在 8 行表最后一行下方（实测表底 y=532，背景底 ~560）。
				// 不遮挡原生表格与烘焙标签；用小字号在 y≈542 一行显示，保留完整功能且不破坏复刻。
				const int16_t dx = 132;                 // 与技能表首列左边界对齐
				const int16_t dx_step = 135;            // 6 列均分于 x=132..942
				const int16_t dy = 542;                 // 表底 532 之后、背景底 560 之前
				for (int i = 0; i < 6; ++i)
				{
					const int16_t x = static_cast<int16_t>(dx + i * dx_step);
					Text lab(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::LIGHTGREY, dlabels[i]);
					Text val(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, dvalues[i]);
					lab.draw(DrawArgument(org + Point<int16_t>(x, dy)) + fade);
					val.draw(DrawArgument(org + Point<int16_t>(x + 52, dy)) + fade);
				}

				Text pg(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::LIGHTGREY,
					std::to_string(page + 1));
				pg.draw(DrawArgument(org + Point<int16_t>(MAIN_W - 60, MAIN_H - 60)) + fade);
			}
		}

		draw_buttons(fade);
		(void)inter;
	}

	void UIBattleStats::update()
	{
		UIElement::update();
	}

	Button::State UIBattleStats::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case BtClose:
			close();
			break;
		case BtMini:
			if (mode == Mode::Main)
			{
				mode = Mode::Mini;
				dimension = Point<int16_t>(MINI_W, MINI_H);
			}
			else
			{
				mode = Mode::Main;
				dimension = Point<int16_t>(MAIN_W, MAIN_H);
			}
			clamp_drag_position();
			break;
		case BtStart:
			send_request(true, true, false); // 新建测定（bIsNew=1，重置数据）
			BattleStats::get().reset();
			DamageRank::get().reset();       // 新统计重置逐技能表，避免旧技能行残留
			page = 0;
			local_start_ms = now_ms();
			rebuild_rows();
			break;
		case BtEnd:
			send_request(false, false, false); // 结束测定
			BattleStats::get().set_local_running(false);
			rebuild_rows();
			break;
		case BtLeft:
			if (page > 0) --page;
			rebuild_rows();
			break;
		case BtRight:
			if ((page + 1) * DETAIL_COLS < static_cast<int32_t>(DamageRank::get().skill_count())) ++page;
			rebuild_rows();
			break;
		case BtHelp:
			UI::get().show_text(Tooltip::Parent::TEXT,
				cn("battlestats.help", "开始测定后，战斗时间/击杀/金币/经验将实时统计，最多 60 分钟。"));
			break;
		default:
			break;
		}
		return Button::State::NORMAL;
	}

	Cursor::State UIBattleStats::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 交给基类按钮状态机处理按钮（含 NORMAL+clicked 补触发修复）；
		// 拖拽由 UIDragElement 兜底。按钮命中时不拖动窗口。
		for (const auto& kv : buttons)
		{
			AreaButton* a = static_cast<AreaButton*>(kv.second.get());
			if (a && a->is_active() && a->bounds(position).contains(cursorpos))
				return UIElement::send_cursor(clicked, cursorpos);
		}
		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	void UIBattleStats::remove_cursor()
	{
		UIDragElement::remove_cursor();
	}

	void UIBattleStats::send_key(int32_t keycode, bool pressed, bool escape)
	{
		(void)keycode;
		if (pressed && escape)
			close();
	}

	UIElement::Type UIBattleStats::get_type() const
	{
		return TYPE;
	}

	void UIBattleStats::reload()
	{
		rebuild_rows();
	}

	void UIBattleStats::rebuild_rows()
	{
		// 技能表数据在 draw() 中直接读 DamageRank::snapshot_skills()（服务端 dpt 逐技能下发）。
		// 这里只夹取当前页范围，避免翻页越界。
		const int32_t skill_pages = static_cast<int32_t>(DamageRank::get().skill_count() + DETAIL_COLS - 1) / DETAIL_COLS;
		if (skill_pages > 0 && page >= skill_pages)
			page = skill_pages - 1;
		if (page < 0)
			page = 0;
	}

	std::string UIBattleStats::fmt_num(uint64_t v)
	{
		const std::string s = std::to_string(v);
		std::string out;
		for (size_t i = 0; i < s.size(); ++i)
		{
			if (i && (s.size() - i) % 3 == 0)
				out.push_back(',');
			out.push_back(s[i]);
		}
		return out;
	}

	void UIBattleStats::sort_skills(std::vector<DamageRank::SkillEntry>& skills) const
	{
		// combo:Sort 7 项排序全部落地（原生 :1100 语义）：
		// 队列=原顺序 / 累计伤害 / 使用次数 / 平均伤害(1次) / 攻击次数 / 最高伤害 / 最低伤害。
		auto avg = [](const DamageRank::SkillEntry& s) -> uint64_t {
			return s.count > 0 ? s.total_damage / static_cast<uint64_t>(s.count) : 0;
		};
		switch (sort_key)
		{
		case SortKey::Damage:
			std::sort(skills.begin(), skills.end(), [](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return a.total_damage > b.total_damage; });
			break;
		case SortKey::Count:
			std::sort(skills.begin(), skills.end(), [](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return a.count > b.count; });
			break;
		case SortKey::AvgDamage:
			std::sort(skills.begin(), skills.end(), [&avg](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return avg(a) > avg(b); });
			break;
		case SortKey::AttackNum:
			std::sort(skills.begin(), skills.end(), [](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return a.count > b.count; });
			break;
		case SortKey::MaxDamage:
			std::sort(skills.begin(), skills.end(), [](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return a.max_damage > b.max_damage; });
			break;
		case SortKey::MinDamage:
			std::sort(skills.begin(), skills.end(), [](const DamageRank::SkillEntry& a, const DamageRank::SkillEntry& b) {
				return a.min_damage < b.min_damage; });
			break;
		case SortKey::Order:
		default:
			break;
		}
	}

	void UIBattleStats::send_request(bool on, bool isNew, bool clear) const
	{
		BattleStatsRequestPacket packet(on, isNew, clear);
		packet.dispatch();
		if (on && !isNew)
			BattleStats::get().set_local_running(true);
		LOG(LOG_DEBUG, "UIBattleStats request 0x3BC on=" << (int)on
			<< " new=" << (int)isNew << " clear=" << (int)clear);
	}

	void UIBattleStats::close()
	{
		send_request(false, false, false);
		BattleStats::get().set_local_running(false);
		deactivate();
	}
}
