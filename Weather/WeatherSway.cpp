//////////////////////////////////////////////////////////////////////////////////
// 草木摇摆 MVP：CPU 行剪切 → MemoryTexture；风相位驱动帧。
//////////////////////////////////////////////////////////////////////////////////
#include "../MapleStory.h"
#include "WeatherSway.h"
#include "WeatherWind.h"
#include "WeatherState.h"

#include "../Graphics/GraphicsGL.h"
#include "../Graphics/Texture.h"
#include "../Util/Resource/ResourceService.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#include <nlnx/wz.hpp>
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>

namespace ms
{
	namespace weather
	{
		namespace
		{
			struct WhiteItem { const char* os; const char* l0; const char* l1; };
			// 草木摇摆白名单。2026-12-18 扩充：原仅射手村 2 项，现纳入各地常见
			// 草丛/树木/花朵 bank，让"风吹草动"在更多地图生效（未命中则无操作，安全）。
			constexpr WhiteItem kWhite[] = {
				{ "acc1", "grassySoil", "nature" },
				{ "acc1", "grassySoil", "nature1" },
				{ "acc1", "grassySoil", "nature2" },
				{ "acc1", "grassySoil", "nature3" },
				{ "acc1", "grassySoil", "flower" },
				{ "acc1", "grassySoil", "flower1" },
				{ "acc1", "grassySoil", "tree" },
				{ "acc1", "grassySoil", "tree1" },
				{ "acc1", "grassySoil", "bush" },
				{ "acc1", "grassySoil", "bush1" },
			};

			bool is_white(const std::string& os, const std::string& l0, const std::string& l1)
			{
				for (const auto& w : kWhite)
				{
					if (os == w.os && l0 == w.l0 && l1 == w.l1)
						return true;
				}
				return false;
			}

#ifdef USE_NX
			// 与路灯同因：Map 合并根常取不到后加/部分 Obj bank，改单文件 open_single。
			nl::node sway_obj_img(const std::string& bank)
			{
				static std::map<std::string, nl::node> cache;
				static std::map<std::string, std::unique_ptr<nl::img_file>> files;
				auto it = cache.find(bank);
				if (it != cache.end())
					return it->second;
				nl::node root;
				const std::string& base = res::ResourceService::get().base();
				std::string path = base + "/Map/Obj/" + bank + ".img";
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
						files.emplace(bank, std::move(f));
					}
					catch (...)
					{
						root = nl::node();
					}
				}
				cache.emplace(bank, root);
				return root;
			}
#endif
		}

		Sway& Sway::get()
		{
			static Sway instance;
			return instance;
		}

		uint32_t Sway::pos_key(Point<int16_t> p)
		{
			return (static_cast<uint32_t>(static_cast<uint16_t>(p.x())) << 16)
				| static_cast<uint16_t>(p.y());
		}

		void Sway::clear()
		{
			entries_.clear();
			by_pos_.clear();
			elapsed_ms_ = 0;
			pixels_used_ = 0;
		}

		bool Sway::build_frames(const Texture& src, Entry& out)
		{
			std::vector<uint8_t> src_px;
			if (!src.copy_pixels(src_px) || src_px.empty())
				return false;
			const int w = src.width();
			const int h = src.height();
			if (w <= 2 || h <= 4)
				return false;
			const int pad = std::max(4, static_cast<int>(std::ceil(h * kLeanMax)) + 2);
			const int dw = w + pad * 2;
			const int dh = h;
			const size_t cost = static_cast<size_t>(dw) * dh * kFrames;
			if (pixels_used_ + cost > kPixelBudget)
				return false;

			out.origin = Point<int16_t>(
				static_cast<int16_t>(src.get_origin().x() + pad),
				src.get_origin().y());
			out.frames.clear();
			out.frames.resize(kFrames);

			for (int fi = 0; fi < kFrames; ++fi)
			{
				const float t = (static_cast<float>(fi) - (kFrames - 1) * 0.5f)
					/ ((kFrames - 1) * 0.5f);
				const float lean = t * kLeanMax;
				std::vector<uint8_t> dst(static_cast<size_t>(dw) * dh * 4, 0);
				for (int y = 0; y < h; ++y)
				{
					// 基座钉死：底部 shear=0，顶部满幅。
					const float along = (h <= 1) ? 0.0f
						: static_cast<float>(h - 1 - y) / static_cast<float>(h - 1);
					const int shift = static_cast<int>(std::lround(lean * along * h));
					const int dx = pad + shift;
					for (int x = 0; x < w; ++x)
					{
						const int sx = x;
						const int dxp = x + dx;
						if (dxp < 0 || dxp >= dw)
							continue;
						const size_t si = (static_cast<size_t>(y) * w + sx) * 4;
						const size_t di = (static_cast<size_t>(y) * dw + dxp) * 4;
						dst[di] = src_px[si];
						dst[di + 1] = src_px[si + 1];
						dst[di + 2] = src_px[si + 2];
						dst[di + 3] = src_px[si + 3];
					}
				}
				const size_t id = next_atlas_id_++;
				out.frames[fi].set(id, static_cast<int16_t>(dw), static_cast<int16_t>(dh), std::move(dst));
			}
			pixels_used_ += cost;
			return true;
		}

#ifdef USE_NX
		void Sway::on_map_loaded(nl::node map_src)
		{
			clear();
			if (!map_src)
				return;

			// Map 层 0..7 的 info/obj 列表。
			for (uint8_t layer = 0; layer < 8; ++layer)
			{
				nl::node objs = map_src[std::to_string(layer)]["obj"];
				if (!objs)
					continue;
				for (const auto& n : objs)
				{
					if (static_cast<int>(entries_.size()) >= kMaxObj)
						return;
					const std::string os = n["oS"].get_string();
					const std::string l0 = n["l0"].get_string();
					const std::string l1 = n["l1"].get_string();
					const std::string l2 = n["l2"].get_string();
					if (!is_white(os, l0, l1))
						continue;

					nl::node art = sway_obj_img(os)[l0][l1][l2];
					if (!art)
						art = nl::nx::Map["Obj"][os + ".img"][l0][l1][l2];
					if (!art)
						continue;
					nl::node canvas = art;
					if (art.data_type() != nl::node::type::bitmap)
						canvas = art["0"];
					if (!canvas || canvas.data_type() != nl::node::type::bitmap)
						continue;

					Texture tex(canvas);
					if (!tex.is_valid())
						continue;

					Entry e;
					e.pos = Point<int16_t>(n["x"], n["y"]);
					e.flip = n["f"].get_bool();
					e.phase = static_cast<float>((e.pos.x() * 13 + e.pos.y() * 7) & 1023) / 1023.0f;
					if (!build_frames(tex, e))
						continue;

					const uint32_t key = pos_key(e.pos);
					if (by_pos_.count(key))
						continue;
					by_pos_[key] = entries_.size();
					entries_.push_back(std::move(e));
				}
			}
		}
#endif

		void Sway::update(uint16_t timestep)
		{
			elapsed_ms_ += timestep;
		}

		bool Sway::draw_replacement(Point<int16_t> world_pos, bool flip,
			Point<int16_t> viewpos, float alpha) const
		{
			(void)alpha;
			auto it = by_pos_.find(pos_key(world_pos));
			if (it == by_pos_.end())
				return false;
			const Entry& e = entries_[it->second];
			if (e.frames.empty())
				return false;

			const int wind = Wind::get().prevailing();
			const int force = Wind::get().force_level();
			// 2026-12-18：草木摇摆幅度/周期连续跟随风力等级——
			// 0 微风轻摆（慢、小），3 狂风急摆（快、大），不再二值开关。
			const float wind_amp = std::clamp(std::abs(wind) / 300.0f, 0.10f, 1.0f);
			const float period = (force >= 3) ? 480.0f
				: (force == 2) ? 700.0f
				: (force == 1) ? 1000.0f : 1500.0f;
			// 静天也保留极轻微的自然摇曳（0.12），不是完全静止。
			const float amp = wind_amp * (force >= 2 ? 1.0f : (force == 1 ? 0.70f : 0.35f));
			const float ang = (elapsed_ms_ / period + e.phase) * 6.2831853f;
			float lean_n = std::sin(ang) * amp;
			if (wind < 0)
				lean_n = -lean_n;
			// map lean -1..1 → frame index
			int fi = static_cast<int>(std::lround((lean_n + 1.0f) * 0.5f * (kFrames - 1)));
			fi = std::clamp(fi, 0, kFrames - 1);

			const MemoryTexture& mt = e.frames[static_cast<size_t>(fi)];
			if (!mt.is_valid())
				return false;

			const Point<int16_t> screen = world_pos + viewpos;
			// MemoryTexture::draw 以左上角定位；还原 origin。
			int16_t draw_x = static_cast<int16_t>(screen.x() - e.origin.x());
			const int16_t draw_y = static_cast<int16_t>(screen.y() - e.origin.y());
			if (flip || e.flip)
			{
				// 简易镜像：仍按左上画，水平翻转需 draw_raw_ex；MVP 用未翻镜像近似。
				draw_x = static_cast<int16_t>(screen.x() - (mt.width() - e.origin.x()));
			}
			mt.draw(Point<int16_t>(draw_x, draw_y));
			return true;
		}
	}
}
