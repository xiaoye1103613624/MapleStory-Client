//////////////////////////////////////////////////////////////////////////////////
// 天气渲染实现：昼夜曲线逐字移植自 bundle weather.cpp:363-431（与服务端
// WeatherService.nightLevel() 成对，两端必须一致）；叠加走 GraphicsGL::drawscreenfill。
//////////////////////////////////////////////////////////////////////////////////
// 2026-11-20 修复编译破损：WeatherFx.h 的 nl::node 声明需要 USE_NX + nlnx。
// 必须先包含 MapleStory.h（它 #define USE_NX 并带入 nlnx），否则 WeatherFx.h
// 首次被包含时 USE_NX 未定义/或宏重定义顺序错乱 → "nl 不是类或命名空间"。
#include "../MapleStory.h"

#include "WeatherFx.h"

#include "WeatherState.h"
#include "WeatherConfig.h"
#include "WeatherWind.h"
#include "../Graphics/GraphicsGL.h"
#include "../Constants.h"

#include "../Graphics/Texture.h"
#include "../Gameplay/Physics/FootholdTree.h"   // 2026-12-22 粒子落点：查询可站立平台表面

#ifdef USE_NX
#include <nlnx/nx.hpp>
#include <nlnx/wz.hpp>
#endif

#include <map>
#include <string>
#include <vector>
#include <fstream>
#include <memory>
#include <iterator>

#include "../Util/Resource/ResourceService.h"
#include "../Util/PerfLog.h"   // 2026-12-22 粒子时钟诊断

#include <algorithm>
#include <cmath>

namespace ms
{
	namespace weather
	{

		// 2026-11-23 用户拍板：夜色时段改为黄昏 15:00→17:00 由浅变深、
		// 黎明 04:00→06:00 由深变浅，更像现实天黑节奏。smoothstep 曲线不变、
		// 最黑强度不变（仍由 tint ramp + boost 决定，见 :136-149）。
		// 三端不变量：必须与 WeatherBackLayers.cpp:62-63 及服务端
		// BeiDou-Server_s9/WeatherService.java:290-293 逐字一致；服务端需重启生效。
		static constexpr int DAWN_START = 4 * 60;
		static constexpr int DAWN_END = 6 * 60;
		static constexpr int DUSK_START = 15 * 60;
		static constexpr int DUSK_END = 17 * 60;

		// golden hour（bundle weather.cpp:377-383）：黎明偏粉、黄昏偏金。
		// 2026-11-26 泛白修复：原 DUSK_R=0xFF 会把夜色 tint 的 R 通道抬到 1.0
		// （完全不压暗），叠加黄昏全亮路灯导致整片背景泛白（真机 16:00 水面
		// RGB 29/166/199 → 124/255/255）。暖色三通道全部收敛到「压暗」区间，
		// 强度一并降低，保留暖调但不再洗白山景/水面。
		static constexpr float DAWN_R = 0xC8f, DAWN_G = 0x8Cf, DAWN_B = 0xA0f;
		static constexpr float DUSK_R = 0xC8f, DUSK_G = 0x8Cf, DUSK_B = 0x3Cf;
		// 2026-11-30 泛白再降：黄昏暖色抬亮 R 通道是浅色段偏亮的主因。
		// 0.55→0.35：保留暖调但少抬亮，画面整体更沉；不动 DUSK_R=0xC8f 的
		// 11-26 防泛白底线，也不动三端时段（15:00→17:00）拍板。
		// 2026-12-14 再降 20%：真机 16:34 黄昏背景仍偏亮，0.35×0.8=0.28；
		// 只降暖色抬亮强度，不动 DUSK_R/G/B 与时段曲线。
		static constexpr float GOLDEN_STRENGTH = 0.28f;

		static float golden_factor(float minute, int start, int end)
		{
			if (minute < start || minute >= end)
				return 0.0f;
			const float t = (minute - static_cast<float>(start)) / static_cast<float>(end - start);
			return std::sin(t * 3.14159265f);
		}

		// smoothstep(t)=t²(3-2t)：两端导数 0、中段陡，取代线性，使黄昏/黎明暗变化
		// 更接近真实太阳高度角。必须与服务端 WeatherService.nightLevel() 逐字同步
		// （端到端不变量：包里只发分钟，两端各自用同一函数算 night level）。
		static float smoothstep(float t)
		{
			const float c = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
			return c * c * (3.0f - 2.0f * c);
		}

		static float night_from_minute(float minute)
		{
			if (minute < DAWN_START || minute >= DUSK_END)
				return 1.0f;
			if (minute < DAWN_END)
			{
				const float t = (minute - DAWN_START) / static_cast<float>(DAWN_END - DAWN_START);
				return 1.0f - smoothstep(t);   // 夜→昼
			}
			if (minute < DUSK_START)
				return 0.0f;
			const float t = (minute - DUSK_START) / static_cast<float>(DUSK_END - DUSK_START);
			return smoothstep(t);             // 昼→夜
		}

		static float step_toward(float current, float target, float step)
		{
			if (current < target)
				return current + step < target ? current + step : target;
			if (current > target)
				return current - step > target ? current - step : target;
			return current;
		}

		// 风暴闪电：bundle weatherfx.cpp:1042-1069 的同步脉冲简化版。
		// 用服务端下发的 skyToken + skyElapsedMs 保证全客户端同步；统一 cadence，
		// 不再逐 palette 27 种 pattern（差异对观感影响小，注释记录简化）。
		static uint32_t lightning_hash(uint32_t x)
		{
			x ^= x >> 16; x *= 0x7FEB352Du;
			x ^= x >> 15; x *= 0x846CA68Bu;
			x ^= x >> 16;
			return x;
		}

		// ---------------- 2026-12-18 雷暴重构：远近分层 + 云内电光游走 ----------------
		// 现实闪电不是一条粗糙白线：云层里有远处电光游走（细、暗、偏蓝、只在云内），
		// 偶有一道云地主闪（核心亮白、由粗到细、带支叉）；两者明暗相位不同步。
		// 全部由 skyToken + 窗口确定性生成，全客户端一致；归一化坐标，视口无关。
		struct BoltNode { float x, y; };  // 归一化 0..1（y: 0=云顶 1=地面）
		struct BoltBranch
		{
			std::vector<BoltNode> points;
			float bright = 1.0f;    // 基础亮度
			int width = 2;          // 核心宽度（px @1280 基准）
			bool distant = false;   // 远层：云内游走（细/暗/蓝/上半屏/相位独立）
			float phase = 0.0f;     // 明暗相位偏移（0..1），远近层错开
			float speed = 1.0f;     // 游走/闪烁速度倍率
		};
		static std::vector<BoltBranch> g_bolt_branches;
		static uint32_t g_bolt_seed = 0, g_bolt_window = 0;

		static uint32_t bolt_rand(uint32_t& s)
		{
			s = lightning_hash(s ^ (uint32_t)0x27D4EB2Du);
			return s;
		}
		static float bolt_frac(uint32_t v)   // [0,1)
		{
			return static_cast<float>(v & 0xFFFFu) / 65536.0f;
		}

		// 生成一条折线通道：start→按 jitter/plateau 向下或横向推进。
		// plateau=true 用于云内横向游走（y 基本不变），false 用于云地纵向落地。
		static BoltBranch make_channel(uint32_t& s, float start_x, float start_y,
			int steps, float dx_step, float dy_step, float jitter,
			bool plateau, float bright, int width, bool distant)
		{
			BoltBranch br;
			br.bright = bright;
			br.width = width;
			br.distant = distant;
			br.phase = bolt_frac(bolt_rand(s));
			br.speed = 0.7f + bolt_frac(bolt_rand(s)) * 0.8f;
			float x = start_x, y = start_y;
			for (int i = 0; i <= steps; ++i)
			{
				br.points.push_back({ x, y });
				const float j = (bolt_frac(bolt_rand(s)) - 0.5f) * jitter;
				x = std::max(0.02f, std::min(0.98f, x + dx_step + j));
				y = plateau
					? std::max(0.02f, std::min(0.55f, y + j * 0.4f))   // 云内：锁在上半屏
					: std::min(1.0f, y + dy_step);                      // 落地：单调向下
			}
			return br;
		}

		static void build_bolt(uint32_t seed, uint32_t window)
		{
			g_bolt_branches.clear();
			uint32_t s = lightning_hash(seed ^ (window * (uint32_t)0x9E3779B9u));

			// ① 远层：云内电光游走 2~4 道，横向蜿蜒、细暗偏蓝、只在上半屏，
			//    各自相位/速度不同 → 明暗错落（"云层上多道电光游走"）。
			const int aurora = 2 + static_cast<int>(bolt_rand(s) % 3u);
			for (int k = 0; k < aurora; ++k)
			{
				const float sx = 0.08f + bolt_frac(bolt_rand(s)) * 0.6f;
				const float sy = 0.08f + bolt_frac(bolt_rand(s)) * 0.32f;
				const float dir = (bolt_rand(s) & 1u) ? 1.0f : -1.0f;
				g_bolt_branches.push_back(make_channel(s, sx, sy,
					10 + static_cast<int>(bolt_rand(s) % 8u), dir * 0.035f, 0.0f,
					0.05f, true, 0.30f + bolt_frac(bolt_rand(s)) * 0.20f, 1, true));
			}

			// ② 近层：云地主闪 0~2 道（30% 无落地，只云内闪），由粗到细带支叉。
			const uint32_t ground_roll = bolt_rand(s) % 10u;
			const int ground_count = ground_roll < 3 ? 0 : (ground_roll < 8 ? 1 : 2);
			for (int g = 0; g < ground_count; ++g)
			{
				const float sx = 0.15f + bolt_frac(bolt_rand(s)) * 0.7f;
				BoltBranch trunk = make_channel(s, sx, 0.0f,
					16 + static_cast<int>(bolt_rand(s) % 8u), 0.0f, 0.0f,
					0.09f, false, 1.0f, 3, false);
				// 纵向步长：由 steps 均分（make_channel 的 dy_step 用均分值）
				const float dy = 1.0f / static_cast<float>(trunk.points.size() - 1);
				for (size_t i = 1; i < trunk.points.size(); ++i)
					trunk.points[i].y = std::min(1.0f, trunk.points[i - 1].y + dy);
				g_bolt_branches.push_back(trunk);

				// 支叉：从主闪中下段分出 2~3 条，细且暗。
				const int forks = 2 + static_cast<int>(bolt_rand(s) % 2u);
				for (int f = 0; f < forks; ++f)
				{
					const size_t at = static_cast<size_t>(trunk.points.size() / 3
						+ bolt_rand(s) % (trunk.points.size() > 6 ? trunk.points.size() - 5 : 1));
					if (at >= trunk.points.size()) continue;
					BoltBranch br = make_channel(s, trunk.points[at].x, trunk.points[at].y,
						4 + static_cast<int>(bolt_rand(s) % 5u),
						((bolt_rand(s) & 1u) ? 1.0f : -1.0f) * 0.03f, 0.04f,
						0.03f, false, 0.40f + bolt_frac(bolt_rand(s)) * 0.2f, 1, false);
					g_bolt_branches.push_back(br);
				}
			}
		}

		static float lightning_pulse(uint32_t age_ms, uint32_t seed, uint8_t el_thunder = 0)
		{
			// 2026-12-20：EL_THUNDER 雷暴强度越高，窗口越短（闪得越频繁）。
			const uint32_t window_ms = 12000u / (1u + static_cast<uint32_t>(el_thunder));
			const uint32_t window = age_ms / window_ms;
			const uint32_t h = lightning_hash(seed ^ (window * 0x9E3779B9u));
			if (h % 10u == 0u) return 0.0f;    // 静默窗（10%，原 20% 太稀疏）
			const uint32_t within = age_ms % window_ms;
			// 2026-11-23：闪电可见时长 0.9s→1.5s，让有雨天更容易看到。
			const uint32_t earliest = 500u, pulse = 1500u;
			if (within < earliest || within >= earliest + pulse) return 0.0f;
			const float t = static_cast<float>(within - earliest) / static_cast<float>(pulse);
			// 双闪 envelope：起-落-再起-落（bundle LightningEnvelope 的简化）
			const float env = std::sin(t * 3.14159265f) * (0.6f + 0.4f * ((h >> 8) & 7u) / 7.0f);
			return env > 0.0f ? env : 0.0f;
		}

		Fx& Fx::get()
		{
			static Fx instance;
			return instance;
		}

		void Fx::update(int64_t dt_ms)
		{
			// 2026-12-22：本地动画时钟无条件累加（即使无天气状态），
			// 保证粒子/闪电相位不被 0x373D 重同步钉住（受伤静止的根治）。
			particle_clock_ms_ += static_cast<uint32_t>(dt_ms > 0 ? dt_ms : 0);
			// 2026-12-22 诊断：无条件写独立文件（不依赖 perf_log 开关），
			// 每 2 秒记一次粒子时钟，用来确认受伤时时钟是否停摆。
			{
				static uint32_t last_mark = 0;
				if (particle_clock_ms_ - last_mark >= 2000u)
				{
					last_mark = particle_clock_ms_;
					std::ofstream df("_weather_diag.log", std::ios::app);
					if (df)
						df << "FXCLK t=" << particle_clock_ms_ << " dt=" << dt_ms
						   << " has_state=" << (State::get().has_state() ? 1 : 0)
						   << " allow_fall=" << (State::get().allow_falling() ? 1 : 0) << "\n";
				}
			}

			State& st = State::get();
			if (!st.has_state())
			{
				reset();
				return;
			}

			st.tick(dt_ms);

			const float minute = static_cast<float>(st.minute_of_day());
			const float target_night = night_from_minute(minute);

			// 区域夜色：先取该 region 的 night RGB，再按本 sky 的 boost 压暗。
			const TintRamp& ramp = Config::get().tint_ramp(st.palette_id());
			const Profile& prof = Config::get().profile(st.sky());
			// 通道归一到 0..1（字节夜色越暗值越小）；boost 越大越暗。
			const float base_r = static_cast<float>(ramp.night_r) / 255.0f;
			const float base_g = static_cast<float>(ramp.night_g) / 255.0f;
			const float base_b = static_cast<float>(ramp.night_b) / 255.0f;
			const float dim = 1.0f - prof.boost;

			float tr = target_night * (base_r * dim);
			float tg = target_night * (base_g * dim);
			float tb = target_night * (base_b * dim);

			// golden hour：与 bundle 同口径，boost 大时压掉暖色（暴风雨没有金色黄昏）。
			const float fd = golden_factor(minute, DAWN_START, DAWN_END);
			const float fs = golden_factor(minute, DUSK_START, DUSK_END);
			const float k = (fd > fs ? fd : fs);
			if (k > 0.0f)
			{
				float clear = 1.0f - prof.boost * 2.0f;
				if (clear < 0.0f) clear = 0.0f;
				const float warm = k * GOLDEN_STRENGTH * clear;
				const float wr = (fd > fs ? DAWN_R : DUSK_R) / 255.0f;
				const float wg = (fd > fs ? DAWN_G : DUSK_G) / 255.0f;
				const float wb = (fd > fs ? DAWN_B : DUSK_B) / 255.0f;
				tr += (wr - tr) * warm;
				tg += (wg - tg) * warm;
				tb += (wb - tb) * warm;
			}
			// 2026-11-22 修复色相瞬跳：原 night_mul_* 用 target 直算、无平滑，
			// draw() 却只用平滑的 night_level 作强度 → 0x373D 到达瞬间色相瞬跳。
			// 改为：先平滑 tr/tg/tb（bundle weather.cpp:168-175 fade 追赶），
			// 再用平滑值算乘色系数。强度仍由 night_level_ 平滑驱动。
			const bool snap = (st.flags() & FLAG_SNAP) != 0;
			const float step = snap ? 1.0f : (prof.fade_step > 0.0f ? prof.fade_step : 0.015f);
			tint_r_ = step_toward(tint_r_, tr, step);
			tint_g_ = step_toward(tint_g_, tg, step);
			tint_b_ = step_toward(tint_b_, tb, step);
			night_level_ = step_toward(night_level_, target_night, step);

			const float smooth_r = tint_r_;
			const float smooth_g = tint_g_;
			const float smooth_b = tint_b_;
			night_mul_r_ = base_r * dim + (smooth_r - night_level_ * (base_r * dim));
			night_mul_g_ = base_g * dim + (smooth_g - night_level_ * (base_g * dim));
			night_mul_b_ = base_b * dim + (smooth_b - night_level_ * (base_b * dim));

			// 2026-11-23：闪电触发放宽到"任意有雨天"（RAIN 或 STORM）。
			// 原 STORM-only + rain>=0.70 与 STORM 实际 rain=0.38 不匹配 → 从不触发。
			// 2026-12-20：EL_THUNDER 可让阴天也打雷（不局限雨天），并加速闪电节奏。
			const uint8_t el_thunder = st.element(Element::EL_THUNDER);
			const bool has_rain = (st.sky() == Sky::RAIN || st.sky() == Sky::STORM
				|| st.sky() == Sky::OVERCAST);
			if ((has_rain && prof.rain >= 0.20f || el_thunder > 0) && particle_clock_ms_ > 0)
				lightning_ = lightning_pulse(particle_clock_ms_, st.sky_token(), el_thunder);
			else
				lightning_ = 0.0f;
		}

	void Fx::draw() const
	{
		const State& st = State::get();
		// 室内无夜色；水下允许 tint（allow_tint && !allow_falling）。
		if (!st.has_state() || !st.allow_tint())
			return;

		// 2026-11-21 夜间逻辑根治：原生 bundle 是「逐层 multiply 乘色」——把场景 RGB
		// 按夜色调色板逐像素压暗（weather.cpp:908-920 Argb / 939-941 SceneryColor），
		// 2026-11-23 精确复刻：原生 weather.cpp:2043-2052 ApplySceneryNow 只对
		// tiles/objs/backs（全强度）与 NPC（0.45）逐层乘色，玩家角色/UI 不压暗。
		// 不再全屏 multiply（那会把角色和前景一起压黑，与原生相反）。
		// 分层 tint 由 Stage::draw 通过 GraphicsGL::push_tint(scene_tint()) 实现。
	}

	Color Fx::scene_tint() const
	{
		const float strength = night_level_;
		float r = 1.0f + (night_mul_r_ - 1.0f) * strength;
		float g = 1.0f + (night_mul_g_ - 1.0f) * strength;
		float b = 1.0f + (night_mul_b_ - 1.0f) * strength;
		// 2026-12-20：EL_FROST/EL_ICE 霜冻/结冰 → 场景冷蓝化（红通道降、蓝通道保），
		// 强度 0..3 线性；与夜色乘色叠加，白天也生效（体感"寒气"）。
		const State& st = State::get();
		if (st.has_state())
		{
			const float cold = std::min(1.0f,
				(st.element(Element::EL_FROST) + st.element(Element::EL_ICE)) / 6.0f);
			if (cold > 0.0f)
			{
				r *= 1.0f - 0.22f * cold;
				g *= 1.0f - 0.10f * cold;
				b *= 1.0f + 0.03f * cold;
			}
		}
		return Color(r, g, b, 1.0f);
	}


	// 月光光晕：与月盘同深度（建筑前不画），强度 ∝ night_level。
	void Fx::draw_moon_glow() const
	{
		const State& st = State::get();
		if (!st.has_state() || !st.allow_tint())
			return;
		const float night = night_level_;
		if (night <= 0.01f)
			return;

		const int16_t vw = Constants::Constants::get().get_viewwidth();
		const int16_t vh = Constants::Constants::get().get_viewheight();
		const int16_t mx = static_cast<int16_t>(346 + vw / 2);
		const int16_t my = static_cast<int16_t>(-275 + vh / 2);
		// 2026-11-24 月亮过曝修复：光晕走独立加色批次（GraphicsGL::draw_glow 不受
		// scene_tint 影响），此前半径 300*night + intensity 0.42*night 与月盘同中心
		// 叠加 → 月心过曝、整片天空被抬亮泛白。收敛半径/强度，并把冷白偏蓝改为
		// 更暗的淡蓝月光；月盘自身已随 Stage 注入层 tint 压暗，二者不再双份加亮。
		const int16_t mr = static_cast<int16_t>(180 * night);
		GraphicsGL::get().draw_glow(mx, my, mr, 0.72f, 0.80f, 1.0f, 0.16f * night);
	}

		// 天气粒子：使用 live 真实美术 Effect/WeatherParticles.img
		// （snowFall / blizzardSnow / leafMix / blossomMix / sandGrit；节点与画布尺寸经 _wz 实测：
		//  5x9 / 4x9 / 19x23 / 13x13 / 6x5）。参考实现 weatherfx.cpp:23-43 用"原生粒子 +
		//  密度区分天气"；雨丝无对应美术，仍用自绘细线。
		// Effect 根只绑了 17 项（实测 rootChildren=17、首项 BasicEff.img），
		// WeatherParticles.img 不在其中 → 必须单独加载这一张（用户要求"用客户端资源"）。
		// 与 ImgSource::load_standard 同后端：nl::img_file::open_single + root()。
		nl::node effect_img(const char* filename)
		{
			static std::map<std::string, nl::node> cache;
			static std::map<std::string, std::unique_ptr<nl::img_file>> files;

			auto it = cache.find(filename);
			if (it != cache.end())
				return it->second;

			nl::node root;
			const std::string& base = res::ResourceService::get().base();
			std::string path = base + "/Effect/" + filename;
			std::ifstream in(path, std::ios::binary);
			if (in)
			{
				std::vector<char> buf((std::istreambuf_iterator<char>(in)),
					std::istreambuf_iterator<char>());
				try
				{
					auto f = std::make_unique<nl::img_file>();
					f->open_single(std::move(buf));
					root = f->root();
					files.emplace(filename, std::move(f));
				}
				catch (...)
				{
					root = nl::node();
				}
			}
			cache.emplace(filename, root);
			return root;
			}

		nl::node sound_img(const char* filename)
			{
			static std::map<std::string, nl::node> cache;
			static std::map<std::string, std::unique_ptr<nl::img_file>> files;

			auto it = cache.find(filename);
			if (it != cache.end())
				return it->second;

			nl::node root;
			const std::string& base = res::ResourceService::get().base();
			std::string path = base + "/Sound/" + filename;
			std::ifstream in(path, std::ios::binary);
			if (in)
			{
				std::vector<char> buf((std::istreambuf_iterator<char>(in)),
					std::istreambuf_iterator<char>());
				try
				{
					auto f = std::make_unique<nl::img_file>();
					f->open_single(std::move(buf));
					root = f->root();
					files.emplace(filename, std::move(f));
				}
				catch (...)
				{
					root = nl::node();
				}
			}
			cache.emplace(filename, root);
			return root;
			}

			static const std::vector<Texture>& particle_frames(const char* name)
		{
			static std::map<std::string, std::vector<Texture>> cache;
			auto it = cache.find(name);
			if (it != cache.end())
				return it->second;

			std::vector<Texture> frames;
#ifdef USE_NX
			nl::node root = effect_img("WeatherParticles.img");
			if (!root)
			{
				// 退路：若 Effect 根将来包含该 img，则直接用已绑定的根。
				nl::node eff = nl::nx::Effect["WeatherParticles.img"];
				if (!eff)
					eff = nl::nx::Effect["WeatherParticles"];
				root = eff;
			}
			nl::node node = root[name];
			for (auto sub : node)
			{
				if (sub.data_type() != nl::node::type::bitmap)
					continue;
				Texture t(sub);
				if (t.is_valid())
					frames.push_back(t);
			}
#endif
			return cache.emplace(name, std::move(frames)).first->second;
		}

		// 各天气的粒子参数：groups 用真实美术；雨/风暴用自绘雨丝（无对应美术）。
		// 现实化强度（0轻/1中/2强，0x3741 下发）：密度、速度、大小、alpha、风偏、
		// 雨丝长度/斜度同时变化——真实天气的强弱是多维联动，不是只改一个数。
		// 2026-12-22：粒子正下方最近的可站立平台表面（屏幕 y）。
		// world_y 用粒子当前世界 y（避免只看视口顶导致多层平台命中错误）；
		// 无命中时 get_y_below 返回 borders.second()（地图底边界），用哨兵过滤掉。
		static int16_t particle_surface_screen(int16_t world_x, int16_t world_y,
			int16_t view_y, const FootholdTree* fht)
		{
			if (!fht) return INT16_MAX;
			const int16_t surf = fht->get_y_below(Point<int16_t>(world_x, world_y));
			if (surf >= fht->get_borders().second() - 1) return INT16_MAX;
			return static_cast<int16_t>(surf + view_y);
		}

		void Fx::draw_particles(double viewx, double viewy, const FootholdTree* fht) const
		{
			const State& st = State::get();
			// 仅开放天空落雨雪；水下/室内绝不落粒子（对齐 g_bFallingSkyField=bSky）。
			if (!st.has_state() || !st.allow_falling())
				return;

			const Sky sky = st.sky();
			const Profile& prof = Config::get().profile(sky);
			// 强度档 → 乘数。轻档稀疏慢小、强档密集快大且风偏明显。
			const uint8_t lvl = Config::get().intensity(sky);
			const float densityMul = (lvl == 0) ? 0.35f : (lvl == 2 ? 1.60f : 1.0f);
			const float speedMul   = (lvl == 0) ? 0.70f : (lvl == 2 ? 1.35f : 1.0f);
			const float scaleMul   = (lvl == 0) ? 0.85f : (lvl == 2 ? 1.15f : 1.0f);
			const float alphaMul   = (lvl == 0) ? 0.70f : (lvl == 2 ? 1.0f : 0.90f);
			const float driftMul   = (lvl == 0) ? 0.55f : (lvl == 2 ? 1.40f : 1.0f);
			// 2026-12-20：0x3742 现象强度叠加（EL_RAIN/EL_SNOWFALL 加密、EL_HAIL 冰雹加速变大、
			// EL_DEW 清晨微粒）。与 0x3741 强度档相乘，让管理界面调 EL_* 立刻见效。
			const float elRain = st.element(Element::EL_RAIN) / 3.0f;
			const float elSnow = st.element(Element::EL_SNOWFALL) / 3.0f;
			const float elHail = st.element(Element::EL_HAIL) / 3.0f;
			const float elDew  = st.element(Element::EL_DEW) / 3.0f;
			const bool rainy_sky = (sky == Sky::RAIN || sky == Sky::STORM);
			const float elDensity = 1.0f + 0.8f * (rainy_sky ? elRain : elSnow) + 1.2f * elHail + 0.3f * elDew;
			const float elSpeed = 1.0f + 1.0f * elHail;
			const float elScale = 1.0f + 0.6f * elHail;

			const int wind = Wind::get().prevailing();
			const int spread = Wind::get().spread_for(sky);
			const bool rain = (sky == Sky::RAIN || sky == Sky::STORM);
			if (!rain)
			{
				const char* group = nullptr;
				int count = 0;
				int speed = 0;
				float scale = 2.0f;
				switch (sky)
				{
				// 2026-12-18 阶梯搭配：G1 雪幕氛围层提供柔和大面积降雪，
				// 旧 5x9 像素粒子退居"近景颗粒点缀"——缩小（少糊）、降密度，
				// 强档才明显，避免"放大像素点"的假感。
				case Sky::SNOW:      group = "snowFall";     count = static_cast<int>(150 * (0.55f + 0.45f * prof.cloud)); speed = 130; scale = 1.3f; break;
				case Sky::BLIZZARD:  group = "blizzardSnow"; count = 320; speed = 300; scale = 1.4f; break;
				case Sky::LEAVES:    group = "leafMix";      count = 120; speed = 140; scale = 1.6f; break;
				case Sky::BLOSSOM:   group = "blossomMix";   count = 140; speed = 110; scale = 1.6f; break;
				case Sky::SANDSTORM: group = "sandGrit";     count = 600; speed = 320; scale = 2.2f; break;
				default: break;
				}
				if (group == nullptr)
					return;

				count = static_cast<int>(count * densityMul * elDensity);
				speed = static_cast<int>(speed * speedMul * elSpeed);
				scale *= scaleMul * elScale;

				const std::vector<Texture>& frames = particle_frames(group);
				if (frames.empty())
					return;

				const int16_t vw = Constants::Constants::get().get_viewwidth();
				const int16_t vh = Constants::Constants::get().get_viewheight();
				const uint32_t phase = particle_clock_ms_;
				const float fall_span = static_cast<float>(vh > 1 ? vh : 1);

				for (int i = 0; i < count; ++i)
				{
					const uint32_t h = lightning_hash(static_cast<uint32_t>(i) * 2246822519u + 0x9E3779B9u);
					const uint32_t h2 = lightning_hash(h ^ 0x85EBCA6Bu);
					const uint32_t h3 = lightning_hash(h2 ^ 0xC2B2AE35u);

					const Texture& tex = frames[h % frames.size()];
					const int sh = tex.height();
					// 2026-12-18 景深：远景雪花更小/更慢/更淡，近景反之；真实降雪的纵深感。
					const bool far = (h & 7u) < 3u;   // ~3/8 远景
					const int layer_speed = far ? (speed * 62 / 100) : speed;
					const float layer_scale = scale * (far ? 0.62f : 1.0f);
					// 雪幕(G1/G2 氛围层)为主：雪粒子降低不透明度，只作近景颗粒，
					// 避免旧的放大像素点盖过柔和雪幕造成"假"感。
					const float snow_role = (sky == Sky::SNOW || sky == Sky::BLIZZARD) ? 0.65f : 1.0f;
					const float layer_alpha = alphaMul * snow_role * (far ? 0.55f : 1.0f);
					const int span = vh + sh * 2 + 40;
					const int fall = static_cast<int>((phase * static_cast<uint32_t>(layer_speed) / 1000u + h2 % span) % span) - sh - 20;
					// 主导阵风 × 下落进度 + 每粒扰动 + 轻微 sin 抖动（远景抖动更小）。
					const float progress = std::clamp(static_cast<float>(fall) / fall_span, 0.0f, 1.0f);
					const int part_spread = static_cast<int>(h3 % static_cast<uint32_t>(spread * 2 + 1)) - spread;
					const float wobble_amp = 12.0f * driftMul * (far ? 0.5f : 1.0f);
					const float wobble = std::sin((phase + h3 % 2000) / (far ? 1100.0f : 700.0f)) * wobble_amp;
					// 雪花/花瓣会翻滚：尺寸随相位轻微呼吸。
					const float flut = 1.0f + 0.12f * std::sin((phase + h2 % 1500) / 480.0f);
					const int x = static_cast<int>(
						(h3 % static_cast<uint32_t>(vw))
						+ wind * progress
						+ part_spread * progress
						+ wobble);
					const int px = ((x % vw) + vw) % vw;

					// 2026-12-22：粒子落到可站立平台表面即消失（不再穿平台继续落）。
					// 世界坐标 = 屏幕 - viewpos；probe y 用粒子当前高度，命中其正下方最近平台。
					const int16_t surf = particle_surface_screen(
						static_cast<int16_t>(px - viewx), static_cast<int16_t>(fall - viewy),
						static_cast<int16_t>(viewy), fht);
					const int particle_bottom = fall + static_cast<int>(sh * layer_scale);
					if (surf != INT16_MAX && particle_bottom >= surf)
						continue;

					tex.draw(DrawArgument(Point<int16_t>(static_cast<int16_t>(px), static_cast<int16_t>(fall)),
						layer_scale * flut, layer_scale * flut,
						(0.80f + 0.20f * ((h2 >> 8 & 7) / 7.0f)) * layer_alpha));
				}
				return;
			}

			// 雨/风暴：主导阵风驱动斜落（对齐 weatherwind 路径角）。
			const int16_t vw = Constants::Constants::get().get_viewwidth();
			const int16_t vh = Constants::Constants::get().get_viewheight();
			const uint32_t phase = particle_clock_ms_;
			const float ri = prof.rain < 0.0f ? 0.0f : (prof.rain > 1.0f ? 1.0f : prof.rain);
			const int speed = static_cast<int>((sky == Sky::STORM ? 470.0f : 380.0f) * (0.78f + 0.22f * ri) * speedMul);
			const int count = static_cast<int>(((sky == Sky::STORM ? 140.0f : 110.0f) * (0.5f + 0.5f * ri)) * densityMul * elDensity);
			const float base_alpha = (0.40f + 0.35f * ri) * alphaMul;
			const int drop_h = static_cast<int>(14 * scaleMul) + lvl * 4;
			const int drop_w = (lvl == 2) ? 3 : 2;
			const float fall_span = static_cast<float>(vh > 1 ? vh : 1);
			// 雨丝斜度：整段下落对应的水平位移映射到单根雨丝像素偏斜。
			const int slant_px = static_cast<int>(wind * (static_cast<float>(drop_h) / fall_span));

			for (int i = 0; i < count; ++i)
			{
				const uint32_t h = lightning_hash(static_cast<uint32_t>(i) * 2654435761u);
				const uint32_t h2 = lightning_hash(h ^ 0x5bf03635u);
				// 2026-12-18 景深层：约 1/3 雨滴在远景（更小/更慢/更淡），其余在近景。
				// 远近速度差是雨天纵深感的关键，单层均匀雨丝看起来像"屏幕贴纸"。
				const bool far = (h & 3u) == 0u;
				const int layer_speed = far ? (speed * 68 / 100) : speed;
				const int layer_drop_h = far ? std::max(6, drop_h * 2 / 3) : drop_h;
				const int layer_drop_w = far ? 1 : drop_w;
				const float layer_alpha = base_alpha * (far ? 0.55f : 1.0f);
				const int span = vh + 32;
				const int sy = static_cast<int>((phase * static_cast<uint32_t>(layer_speed) / 1000u + h2 % span) % span) - 16;
				const float progress = std::clamp(static_cast<float>(sy) / fall_span, 0.0f, 1.0f);
				const int part_spread = static_cast<int>(h % static_cast<uint32_t>(spread * 2 + 1)) - spread;
				int sx = static_cast<int>((h % static_cast<uint32_t>(vw)) + wind * progress + part_spread * progress);
				sx = ((sx % vw) + vw) % vw;
				const int layer_slant = static_cast<int>(wind * (static_cast<float>(layer_drop_h) / fall_span));
				const int mid_x = sx + layer_slant / 2;
				const int tip_x = sx + layer_slant;
				// 2026-12-22：雨丝落到可站立平台表面即消失（不再穿平台）。
				const int16_t surf = particle_surface_screen(
					static_cast<int16_t>(sx - viewx), static_cast<int16_t>(sy - viewy),
					static_cast<int16_t>(viewy), fht);
				if (surf != INT16_MAX && sy + layer_drop_h >= surf)
					continue;
				GraphicsGL::get().drawrectangle(static_cast<int16_t>(sx), static_cast<int16_t>(sy),
					static_cast<int16_t>(layer_drop_w), static_cast<int16_t>(layer_drop_h / 2),
					0.74f, 0.86f, 1.0f, layer_alpha);
				GraphicsGL::get().drawrectangle(static_cast<int16_t>(mid_x), static_cast<int16_t>(sy + layer_drop_h / 4),
					static_cast<int16_t>(layer_drop_w), static_cast<int16_t>(layer_drop_h / 2),
					0.74f, 0.86f, 1.0f, layer_alpha * 0.85f);
				GraphicsGL::get().drawrectangle(static_cast<int16_t>(tip_x), static_cast<int16_t>(sy + layer_drop_h / 2),
					static_cast<int16_t>(layer_drop_w), static_cast<int16_t>(layer_drop_h / 2),
					0.74f, 0.86f, 1.0f, layer_alpha * 0.65f);
			}
		}

		// 闪电独立绘制：即使白天(bundle 要求 rain>=0.7 才闪，通常夜色>0)，也必须画在 tint 之后。
		// 2026-12-18 重做：确定性分叉闪电，取代法师技能 thunder 贴图。
		void Fx::draw_lightning() const
		{
			const State& st = State::get();
			if (!st.allow_falling())
				return;
			// 雷暴时云内电光（远层）在落地闪间隙也持续游走，故不能因 lightning_≈0 直接返回；
			// 只在既无脉冲、又非雷暴天空时退出。
			const bool stormy = (st.sky() == Sky::STORM || st.sky() == Sky::RAIN
				|| st.element(Element::EL_THUNDER) > 0);
			if (lightning_ <= 0.01f && !stormy)
				return;

			const int16_t vw = Constants::Constants::get().get_viewwidth();
			const int16_t vh = Constants::Constants::get().get_viewheight();

			// 脉冲剧变时（新窗口）重建闪电几何；同窗口内几何固定，只随 lightning_ 淡入淡出。
			const uint32_t window = particle_clock_ms_ / 12000u;
			if (window != g_bolt_window || g_bolt_seed != st.sky_token())
			{
				g_bolt_window = window;
				g_bolt_seed = st.sky_token();
				build_bolt(st.sky_token(), window);
			}

			// 逐道绘制。远层（云内游走）与近层（云地主闪）分别处理：
			//  - 远层：1px 淡蓝细线、亮度低、按各自相位独立闪烁（云内电光此起彼伏），
			//          只在上半屏；无落点、无光晕（远处看不见触地）。
			//  - 近层：核心由粗到细（上 3px 到下 1px）、白芯+蓝辉光、带支叉；
			//          亮度随全局 lightning_ 脉冲（那一下照亮）。
			// 每段拆成小矩形模拟连续折线，段数小、成本可忽略。
			GraphicsGL& gl = GraphicsGL::get();
			const uint32_t phase_ms = particle_clock_ms_;
			for (const BoltBranch& br : g_bolt_branches)
			{
				// 每道独立明暗：远层快速游走闪烁，近层跟随全局脉冲。
				float local;
				if (br.distant)
				{
					const float w = std::sin((phase_ms * 0.001f * br.speed + br.phase * 6.2832f) * 2.2f);
					local = 0.35f + 0.65f * (w * 0.5f + 0.5f);  // 0.35..1.0 起伏
				}
				else
					local = 1.0f;

				const float segsF = static_cast<float>(br.points.size() > 1 ? br.points.size() - 1 : 1);
				for (size_t i = 1; i < br.points.size(); ++i)
				{
					const BoltNode& a = br.points[i - 1];
					const BoltNode& b = br.points[i];
					const int16_t x0 = static_cast<int16_t>(a.x * vw);
					const int16_t y0 = static_cast<int16_t>(a.y * vh);
					const int16_t x1 = static_cast<int16_t>(b.x * vw);
					const int16_t y1 = static_cast<int16_t>(b.y * vh);
					const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
					// 近层由粗到细：随通道进度线性收窄；远层恒定 1px。
					const float along = static_cast<float>(i) / segsF;
					const int core_w = br.distant ? 1
						: std::max(1, static_cast<int>(br.width + 0.5f - along * (br.width - 1)));
					// 远层用自己的独立明暗（云内持续游走），近层跟随落地脉冲。
					const float alpha = br.distant ? (br.bright * local * 0.8f)
						: (lightning_ * br.bright * local);
					for (int t = 0; t <= steps; ++t)
					{
						const float u = steps > 0 ? static_cast<float>(t) / static_cast<float>(steps) : 0.0f;
						const int16_t px = static_cast<int16_t>(x0 + (x1 - x0) * u);
						const int16_t py = static_cast<int16_t>(y0 + (y1 - y0) * u);
						if (br.distant)
						{
							// 远层：淡蓝细线，仅一层，柔和不刺眼。
							gl.drawrectangle_add(static_cast<int16_t>(px), static_cast<int16_t>(py),
								1, 1, 0.45f, 0.62f, 0.95f, alpha * 0.75f);
						}
						else
						{
							// 近层：白芯（细）+ 蓝辉光（稍宽、更淡），避免"粗白剪贴画"。
							gl.drawrectangle_add(static_cast<int16_t>(px - core_w / 2),
								static_cast<int16_t>(py - core_w / 2),
								static_cast<int16_t>(core_w), static_cast<int16_t>(core_w),
								0.86f, 0.92f, 1.0f, alpha * 0.85f);
							gl.drawrectangle_add(static_cast<int16_t>(px - core_w),
								static_cast<int16_t>(py - core_w),
								static_cast<int16_t>(core_w * 2), static_cast<int16_t>(core_w * 2),
								0.30f, 0.48f, 0.95f, alpha * 0.22f);
						}
					}
				}
			}

			// 落点闪光：只在近层主闪（非远层、非支叉）末端画柔光，且更收敛。
			for (const BoltBranch& br : g_bolt_branches)
			{
				if (br.distant || !br.points.empty() && br.bright < 0.9f)
					continue;
				if (br.points.empty()) continue;
				const BoltNode& end = br.points.back();
				if (end.y < 0.8f) continue;  // 没落地的闪电不画触地光
				gl.draw_glow(static_cast<int16_t>(end.x * vw),
					static_cast<int16_t>(end.y * vh),
					static_cast<int16_t>(70 * lightning_),
					0.70f, 0.82f, 1.0f, 0.32f * lightning_, true);
			}

			// 云层局部照亮：上半屏淡蓝亮一下（比全屏脉冲更真实，不洗白地面/角色）。
			gl.drawrectangle_add(0, 0, vw, static_cast<int16_t>(vh * 0.55f),
				0.70f, 0.80f, 1.0f, lightning_ * 0.18f);
		}

		void Fx::reset()
		{
			night_level_ = 0.0f;
			lightning_ = 0.0f;
			// 与 Fx.h 初值一致：暗色，不是白。
			tint_r_ = 0x4A / 255.0f;
			tint_g_ = 0x5A / 255.0f;
			tint_b_ = 0x8C / 255.0f;
		}
	}
}
