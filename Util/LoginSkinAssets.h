//////////////////////////////////////////////////////////////////////////////////
// Login-chain skin facade (2026-12-10 起恒 083；use_192() 恒 false，192 分支为死代码)。
//
// nlnx exposes a SINGLE global root set (nl::nx::UI/Map/...), so we cannot have a
// second `nl::nx192` namespace. We follow the project's proven HUD pattern
// (UiAssetResolve: UIWindow.img / UIWindow2.img / UIWindow4.img coexist as different
// img names under one nl::nx::UI): 192 login-chain resources are imported as
// ALIASED img names (Login192.img / Gateway192.img / login192.img ...) next to the
// 083 originals. Login-chain classes resolve names through this facade; every
// resolver falls back to the 083 name when the 192 alias is absent, so a partial
// 192 import never blanks/crashes the login screen.
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <string>
#include <nlnx/node.hpp>

namespace ms
{
	namespace LoginSkinAssets
	{
		/// 2026-12-10 起恒 false（登录皮肤固化 083，192 分支为死代码）。
		bool use_192();

		/// Resolve a UI-root img name: "Login.img" -> "Login192.img" in 192 mode.
		/// Falls back to the original name when the alias is not loaded.
		std::string ui_img(const std::string& base);

		/// Resolve a Map/Back img name: "login.img" -> "login192.img" in 192 mode.
		std::string back_img(const std::string& base);

		/// Fetch nl::nx::UI[<resolved name>] with 192->083 fallback.
		nl::node ui_node(const std::string& base);

		/// Fetch a Map/Back node with 192->083 fallback.
		nl::node map_back_node(const std::string& base);

		/// Fetch nl::nx::Map["Obj"][<base>] with 192->083 fallback
		/// (create-char / login signboard scenes: Map["Obj"]["login.img"]).
		nl::node map_obj_node(const std::string& base);
	}
}
