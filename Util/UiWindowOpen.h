//////////////////////////////////////////////////////////////////////////////////
//	UiWindowOpen — gated emplace for SoftKey / cash shells (skip silent empties)
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "UiAssetResolve.h"
#include "Misc.h"
#include "../IO/UI.h"

#include <string>
#include <utility>

namespace ms
{
	// 缺可用根则 diag + 跳过 emplace，避免空壳 active 静默占键。
	template <typename T, typename... Args>
	bool open_window_gated(const char* tag, const char* window_name, Args&&... args)
	{
#ifdef USE_NX
		nl::node root = UiAssetResolve::window(window_name);
		if (!UiAssetResolve::usable(root))
		{
			UiAssetResolve::diag_once(
				std::string("open ") + tag,
				std::string("open skipped — 预留/missing: ") + tag);
			LOG(LOG_WARN, "UI: open skipped [" << tag << "] — asset unusable");
			return false;
		}
#else
		(void)tag;
		(void)window_name;
#endif
		auto ui = UI::get().get_element<T>();
		if (!ui)
			UI::get().emplace<T>(std::forward<Args>(args)...);
		else if (!ui->is_active())
			ui->makeactive();
		return true;
	}
}
