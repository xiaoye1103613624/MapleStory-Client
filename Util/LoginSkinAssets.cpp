//////////////////////////////////////////////////////////////////////////////////
// Login-chain skin facade implementation. See header for the aliased-img rationale.
//////////////////////////////////////////////////////////////////////////////////
#include "LoginSkinAssets.h"

#include "../Configuration.h"
#include "Resource/ImgSource.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace LoginSkinAssets
	{
		bool use_192()
		{
			// 2026-12-08: 192登录全移除，恒false锁死083（192分支成死代码）。
			return false;
		}

		std::string ui_img(const std::string& base)
		{
			if (!use_192())
				return base;

			// Login.img -> Login192.img (only the leading component is aliased).
			const size_t dot = base.find('.');
			if (dot == std::string::npos)
				return base + "192";
			return base.substr(0, dot) + "192" + base.substr(dot);
		}

		std::string back_img(const std::string& base)
		{
			if (!use_192())
				return base;

			const size_t dot = base.find('.');
			if (dot == std::string::npos)
				return base + "192";
			return base.substr(0, dot) + "192" + base.substr(dot);
		}

#ifdef USE_NX
		nl::node ui_node(const std::string& base)
		{
			if (use_192())
			{
				nl::node alias = nl::nx::UI[ui_img(base)];
				if (alias)
					return alias;
			}
			return nl::nx::UI[base];
		}

		nl::node map_back_node(const std::string& base)
		{
			// 2026-12-08 快速登录：独立5img root优先（不依赖全局Map树，不悬垂）。
			if (Configuration::get().get_fast_login())
			{
				nl::node fast = ms::res::ImgSource::login_imgs_root()["Back"][base];
				if (fast)
					return fast;
			}
			// Map001/Back/<base> and Map/Back/<base> both exist; probe alias first.
			if (use_192())
			{
				nl::node alias = nl::nx::Map001["Back"][back_img(base)];
				if (alias)
					return alias;
			}
			return nl::nx::Map001["Back"][base];
		}

		nl::node map_obj_node(const std::string& base)
		{
			// 2026-12-08 快速登录：独立5img root优先（不依赖全局Map树，不悬垂）。
			if (Configuration::get().get_fast_login())
			{
				nl::node fast = ms::res::ImgSource::login_imgs_root()["Obj"][base];
				if (fast)
					return fast;
			}
			// nl::nx::Map["Obj"][<base>] (login.img scene boards).
			if (use_192())
			{
				nl::node alias = nl::nx::Map["Obj"][back_img(base)];
				if (alias)
					return alias;
			}
			return nl::nx::Map["Obj"][base];
		}
#else
		nl::node ui_node(const std::string&) { return nl::node(); }
		nl::node map_back_node(const std::string&) { return nl::node(); }
		nl::node map_obj_node(const std::string&) { return nl::node(); }
#endif
	}
}
