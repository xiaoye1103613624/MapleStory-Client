//////////////////////////////////////////////////////////////////////////////////
// 天气氛围层实现（2026-12-18）。素材为 staging 中的 ARGB8888 整屏动画/单帧。
// 只从 Effect 目录按文件独立加载；未生成则静默跳过（真机无该包也不受影响）。
// 分层：前景（雪幕/雨幕/雾）+ 天空（G3 暗乌云 / G5 晴暖光柱）。
// 素材为照片级真实，故 G3/G5 先在离线重着色为暗云/加色暖光，避免像素场景被洗白。
//////////////////////////////////////////////////////////////////////////////////
#include "../MapleStory.h"
#include "WeatherOverlays.h"
#include "WeatherState.h"
#include "WeatherConfig.h"
#include "WeatherFx.h"

#include "../Constants.h"
#include "../Graphics/GraphicsGL.h"
#include "../Util/Resource/ResourceService.h"
#include "../Util/PerfLog.h"   // 2026-12-22 氛围层动画诊断

#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <algorithm>

namespace ms
{
	namespace weather
	{
		Overlays& Overlays::get()
		{
			static Overlays instance;
			return instance;
		}

		void Overlays::clear()
		{
			for (int i = 0; i < OV_COUNT; ++i)
			{
				anims_[i] = Animation();
				loaded_[i] = false;
#ifdef USE_NX
				files_[i].reset();
#endif
			}
			tried_ = false;
		}

#ifdef USE_NX
		static bool load_overlay(const char* filename, std::unique_ptr<nl::img_file>& file,
			Animation& anim)
		{
			const std::string& base = res::ResourceService::get().base();
			std::string path = base + "/Effect/" + filename;
			std::ifstream in(path, std::ios::binary);
			if (!in)
				return false;
			std::vector<char> buf((std::istreambuf_iterator<char>(in)),
				std::istreambuf_iterator<char>());
			try
			{
				auto f = std::make_unique<nl::img_file>();
				f->open_single(std::move(buf));
				nl::node root = f->root();
				nl::node seq = root["0"];
				if (!seq)
					return false;
				Animation a(seq);
				if (a.get_frame_count() == 0)
					return false;
				file = std::move(f);
				anim = a;
				return true;
			}
			catch (...)
			{
				return false;
			}
		}
#endif

		void Overlays::ensure()
		{
			if (tried_)
				return;
			tried_ = true;
#ifdef USE_NX
			loaded_[OV_SNOW]       = load_overlay("WeatherOverlaySnow.img", files_[OV_SNOW], anims_[OV_SNOW]);
			loaded_[OV_RAIN]       = load_overlay("WeatherOverlayRain.img", files_[OV_RAIN], anims_[OV_RAIN]);
			loaded_[OV_FOG]        = load_overlay("WeatherOverlayFog.img",  files_[OV_FOG],  anims_[OV_FOG]);
			loaded_[OV_STORMCLOUD] = load_overlay("WeatherStormCloud.img", files_[OV_STORMCLOUD], anims_[OV_STORMCLOUD]);
			loaded_[OV_SUNGLOW]    = load_overlay("WeatherSunGlow.img",    files_[OV_SUNGLOW],    anims_[OV_SUNGLOW]);
#endif
		}

		void Overlays::update(uint16_t timestep)
		{
			ensure();
			for (int i = 0; i < OV_COUNT; ++i)
				if (loaded_[i])
					anims_[i].update(timestep);
			// 2026-12-22 诊断：无条件写独立文件（不依赖 perf_log 开关），
			// 每 2 秒记各层帧索引，确认受伤时氛围层动画是否停摆。
			{
				static uint32_t ticks = 0;
				if ((ticks += timestep) >= 2000u)
				{
					ticks = 0;
					std::ofstream df("_weather_diag.log", std::ios::app);
					if (df)
					{
						df << "OVFRM";
						for (int i = 0; i < OV_COUNT; ++i)
							df << " " << i << "=" << (loaded_[i] ? anims_[i].get_frame_index() : -1);
						df << "\n";
					}
				}
			}
		}

		void Overlays::draw_layer(int idx, float target, bool additive) const
		{
			if (!loaded_[idx] || target <= 0.01f)
				return;
			const Animation& anim = anims_[idx];
			Point<int16_t> dim = anim.get_dimensions();
			if (dim.x() <= 0 || dim.y() <= 0)
				return;
			const int16_t vw = Constants::Constants::get().get_viewwidth();
			const int16_t vh = Constants::Constants::get().get_viewheight();
			// cover 拉伸铺满视口（按当前视口，宽高比变化也不露底）。
			const double scale = std::max(static_cast<double>(vw) / dim.x(),
				static_cast<double>(vh) / dim.y());
			const int16_t dw = static_cast<int16_t>(dim.x() * scale);
			const int16_t dh = static_cast<int16_t>(dim.y() * scale);
			const int16_t dx = static_cast<int16_t>((vw - dw) / 2);
			const int16_t dy = static_cast<int16_t>((vh - dh) / 2);
			if (additive)
			{
				// 加色暖光：用 Color 的 alpha 走正常批次即可（动画本身是暖色低 alpha 图，
				// 叠在天空上呈暖意；GraphicsGL 的加色批次没有纹理接口，故用普通半透明）。
				anim.draw(DrawArgument(Point<int16_t>(dx, dy), Point<int16_t>(dx, dy),
					Point<int16_t>(dw, dh), 1.0f, 1.0f, target, 0.0f), target);
			}
			else
			{
				anim.draw(DrawArgument(Point<int16_t>(dx, dy), Point<int16_t>(dx, dy),
					Point<int16_t>(dw, dh), 1.0f, 1.0f, target, 0.0f), target);
			}
		}

		void Overlays::draw_front(double viewx, double viewy) const
		{
			(void)viewx; (void)viewy;
			const State& st = State::get();
			if (!st.has_state() || !st.allow_falling())
				return;
			const Sky sky = st.sky();
			const Config& cfg = Config::get();
			const Profile& prof = cfg.profile(sky);
			const uint8_t lvl = cfg.intensity(sky);

			// 阶梯搭配：强度档决定氛围层 alpha。轻档稀薄、强档浓密（与粒子/地表分级一致）。
			const float iscale = lvl == 0 ? 0.65f : (lvl == 2 ? 1.15f : 1.0f);
			float snow = 0.0f, rain = 0.0f, fog = 0.0f;
			if (sky == Sky::SNOW || sky == Sky::BLIZZARD)
				snow = (sky == Sky::BLIZZARD ? 0.90f : 0.70f) * iscale;
			if (sky == Sky::RAIN || sky == Sky::STORM)
				rain = (sky == Sky::STORM ? 0.85f : 0.62f * (0.5f + 0.5f * prof.rain)) * iscale;
			const float elfog = st.element(Element::EL_FOG) / 3.0f;
			const bool stormfog = (sky == Sky::STORM || sky == Sky::BLIZZARD);
			fog = std::max(elfog, stormfog ? 0.55f : 0.0f);
			draw_layer(OV_SNOW, snow, false);
			draw_layer(OV_RAIN, rain, false);
			draw_layer(OV_FOG, fog, false);
		}

		void Overlays::draw_sky(double viewx, double viewy) const
		{
			(void)viewx; (void)viewy;
			const State& st = State::get();
			if (!st.has_state())
				return;
			const Sky sky = st.sky();
			const uint8_t lvl = Config::get().intensity(sky);
			const float iscale = lvl == 0 ? 0.75f : (lvl == 2 ? 1.15f : 1.0f);

			// G3 暗乌云：阴天/雨/风暴/暴雪时作为天空暗化层（只上半屏、低 alpha，不洗白场景）。
			// 强度越高越浓；与已有像素风云层叠加，增加"乌云密布"的厚重感。
			float cloud = 0.0f;
			if (sky == Sky::OVERCAST)          cloud = 0.55f * iscale;
			else if (sky == Sky::RAIN)          cloud = 0.45f * iscale;
			else if (sky == Sky::STORM)         cloud = 0.85f * iscale;
			else if (sky == Sky::BLIZZARD)      cloud = 0.70f * iscale;
			else if (sky == Sky::SANDSTORM)     cloud = 0.50f * iscale;
			draw_layer(OV_STORMCLOUD, cloud, false);

			// G5 晴暖光柱：仅晴天白天（无夜色）叠加，强化"晴空万里"暖意；
			// 黄昏（night 浅）也保留一点。夜间关闭。
			const float night = ms::weather::Fx::get().night_level();
			float sun = 0.0f;
			if (sky == Sky::CLEAR && night < 0.35f)
				sun = (0.25f * (1.0f - night / 0.35f)) * iscale;
			// 2026-12-20：EL_LIGHT 光线强度可在任意天空加暖光（晴天更亮、阴天微弱透云）。
			const float elLight = st.element(Element::EL_LIGHT) / 3.0f;
			if (elLight > 0.0f && night < 0.6f)
				sun = std::max(sun, (0.15f + 0.35f * elLight) * (1.0f - night / 0.6f));
			// 2026-12-20：沙尘暴白天用 G5 暖金素材做"金色沙尘"氛围（低 alpha，不刺眼）。
			if (sky == Sky::SANDSTORM && night < 0.5f)
				sun = std::max(sun, 0.22f * (1.0f - night / 0.5f));
			draw_layer(OV_SUNGLOW, sun, false);
		}
	}
}
