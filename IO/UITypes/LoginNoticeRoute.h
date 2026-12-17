//////////////////////////////////////////////////////////////////////////////////
//	LoginNoticeRoute.h — 登录/退出确认弹窗统一路由（2026-12-17）
//
//	口径（用户拍板）：
//	  · 弹窗内文字本应是「图文行」= WZ 烘焙字图（Login.img/Notice/text/N）。
//	  · 有烘焙字图的 message → 继续走 UILoginNotice（羊皮纸 + 图文行），不动。
//	  · 本端自写的中文文案（自定义内容）→ 一律改走「游戏内通用蓝色弹窗」
//	    UIOk / UIYesNo（Basic.img/Notice3，蓝标题 + 白内容 + BtOK2/BtCancel2）。
//	    原因：羊皮纸背板上用运行时 Text 画中文会残缺 + 位置不对（FreeType 字模
//	    与 WZ 位图字高不同，旧实现 text_pos 靠魔数对齐仍失真）。
//
//	退出确认 / 职业确认同样属于「自定义中文内容」，直接走 UIYesNo；
//	不再用羊皮纸 UIQuitConfirm / UIClassConfirm 壳。
//	所有 helper 都是 header-only 模板，emplace 的 TYPE 与回调链与调用点一一对应。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "UILoginNotice.h"
#include "UINotice.h"

#include "../../Util/Locale.h"
#include "../UI.h"

namespace ms
{
	namespace login_notice_route
	{
		/// 是否为本端自写中文文案（无 WZ 烘焙图文行）的 message。
		/// 只有这四类走 UIOk 蓝色弹窗；其余 message 的 text/N 位图存在，保留羊皮纸图文行。
		inline bool is_custom(uint16_t message)
		{
			return message == UILoginNotice::Message::WRONG_PASSWORD
				|| message == UILoginNotice::Message::UNKNOWN_ERROR
				|| message == UILoginNotice::Message::ALREADY_LOGGED_IN
				|| message == UILoginNotice::Message::CONFIRM_EXIT;
		}

		/// 自定义文案对应的 locale key（缺键由 Locale::text 回退英文字面值）。
		inline const char* key(uint16_t message)
		{
			switch (message)
			{
				case UILoginNotice::Message::WRONG_PASSWORD:    return "login.err_wrong_password";
				case UILoginNotice::Message::ALREADY_LOGGED_IN: return "login.err_already_logged_in";
				case UILoginNotice::Message::UNKNOWN_ERROR:     return "login.err_unknown_error";
				case UILoginNotice::Message::CONFIRM_EXIT:      return "login.quit_confirm";
				default:                                        return "login.err_unknown_error";
			}
		}

		/// 单按钮（确定）自定义文案：自定义→UIOk 蓝弹窗；否则→UILoginNotice 羊皮纸图文行。
		/// okhandler 在两种路径下语义一致（点确定/回车触发）。
		inline void ok(uint16_t message, std::function<void()> okhandler)
		{
			if (is_custom(message))
			{
				std::string text = Locale::text(key(message));
				UI::get().emplace<UIOk>(text, [okhandler](bool) { okhandler(); });
			}
			else
			{
				UI::get().emplace<UILoginNotice>(message, okhandler);
			}
		}

		/// 双按钮（确定/取消）自定义文案：自定义→UIYesNo 蓝弹窗；否则→UILoginNotice 羊皮纸图文行。
		inline void yesno(uint16_t message, std::function<void()> okhandler, std::function<void()> cancelhandler)
		{
			if (is_custom(message))
			{
				std::string text = Locale::text(key(message));
				UI::get().emplace<UIYesNo>(text, [okhandler, cancelhandler](bool yes)
				{
					(yes ? okhandler : cancelhandler)();
				});
			}
			else
			{
				UI::get().emplace<UILoginNotice>(message, okhandler, cancelhandler);
			}
		}

		/// 退出确认（原 UIQuitConfirm 羊皮纸壳）：改走游戏内通用蓝色弹窗 UIYesNo。
		/// 确定 → UI::quit()（与旧 UIQuitConfirm::button_pressed BT_OK 完全一致）；
		/// 取消 / ESC → 关闭（UIYesNo 自带 ESC→yesnohandler(false)）。
		inline void quit_confirm()
		{
			std::string text = Locale::text("login.quit_confirm");
			UI::get().emplace<UIYesNo>(text, [](bool yes)
			{
				if (yes)
					UI::get().quit();
			});
		}

		/// 职业确认（原 UIClassConfirm）：文案为运行时中文，同样改走通用蓝色弹窗。
		/// 确定 → okhandler；取消 → 无操作（旧 UIClassConfirm 取消侧本就无 handler）。
		inline void class_confirm(std::function<void()> okhandler)
		{
			std::string text = Locale::text("login.class_confirm");
			UI::get().emplace<UIYesNo>(text, [okhandler](bool yes)
			{
				if (yes)
					okhandler();
			});
		}

		/// 职业不可用提示（原 UIClassConfirm unavailable=true，单确定钮）：走通用 UIOk。
		/// 旧 UIClassConfirm::button_pressed(OK) 无论可用与否都调用 okhandler，这里保持一致。
		inline void class_unavailable(std::function<void()> okhandler)
		{
			std::string text = Locale::text("login.class_unavailable");
			UI::get().emplace<UIOk>(text, [okhandler](bool) { okhandler(); });
		}
	}
}
