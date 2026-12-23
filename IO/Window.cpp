////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
////////////////////////////////////////////////////////////////////////////////
#include "Window.h"

#include "UI.h"

#include "../Character/CharStats.h"
#include "../Character/Player.h"
#include "../Data/JobData.h"
#include "../Gameplay/Stage.h"
#include "../Graphics/GraphicsGL.h"

#include "../Configuration.h"
#include "../Util/PerfLog.h"
#include "../MapleStory.h"
#include "../Timer.h"
#include "../Util/ResolutionTiers.h"
#include "../Net/Session.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <imm.h>
#pragma comment(lib, "imm32.lib")
#endif

#include <SDL3/SDL.h>

// stb_image 的单例实现：仅本翻译单元定义，供下方 init() 加载窗口图标 Icon.png 使用。
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

// stb_image_write 的单例实现：截图落 PNG（B4-7）。全工程只有这一处定义实现宏。
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <string>

#include <fstream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include "../Util/Locale.h"
namespace ms
{
	// The game's key handling is expressed with GLFW's key code values (see
	// IO/KeyCodes.h): printable keys are their ASCII/Unicode code point and
	// special keys start at 256. SDL reports USB HID based scancodes instead,
	// so every incoming key is translated back into the matching code here.
	// Translating at this single point keeps the key tables and every bit of
	// game logic untouched.
	int32_t glfw_key_from_scancode(SDL_Scancode scancode)
	{
		// Letters: GLFW uses the upper-case ASCII code.
		if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
			return GLFW_KEY_A + static_cast<int32_t>(scancode - SDL_SCANCODE_A);

		// Digits: the scancode order is 1..9 followed by 0.
		if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
			return GLFW_KEY_1 + static_cast<int32_t>(scancode - SDL_SCANCODE_1);

		switch (scancode)
		{
			case SDL_SCANCODE_0:
				return GLFW_KEY_0;
			case SDL_SCANCODE_RETURN:
				return GLFW_KEY_ENTER;
			case SDL_SCANCODE_ESCAPE:
				return GLFW_KEY_ESCAPE;
			case SDL_SCANCODE_BACKSPACE:
				return GLFW_KEY_BACKSPACE;
			case SDL_SCANCODE_TAB:
				return GLFW_KEY_TAB;
			case SDL_SCANCODE_SPACE:
				return GLFW_KEY_SPACE;
			case SDL_SCANCODE_CAPSLOCK:
				return GLFW_KEY_CAPS_LOCK;
			case SDL_SCANCODE_F1:
				return GLFW_KEY_F1;
			case SDL_SCANCODE_F2:
				return GLFW_KEY_F2;
			case SDL_SCANCODE_F3:
				return GLFW_KEY_F3;
			case SDL_SCANCODE_F4:
				return GLFW_KEY_F4;
			case SDL_SCANCODE_F5:
				return GLFW_KEY_F5;
			case SDL_SCANCODE_F6:
				return GLFW_KEY_F6;
			case SDL_SCANCODE_F7:
				return GLFW_KEY_F7;
			case SDL_SCANCODE_F8:
				return GLFW_KEY_F8;
			case SDL_SCANCODE_F9:
				return GLFW_KEY_F9;
			case SDL_SCANCODE_F10:
				return GLFW_KEY_F10;
			case SDL_SCANCODE_F11:
				return GLFW_KEY_F11;
			case SDL_SCANCODE_F12:
				return GLFW_KEY_F12;
			case SDL_SCANCODE_PRINTSCREEN:
				return GLFW_KEY_PRINT_SCREEN;
			case SDL_SCANCODE_SCROLLLOCK:
				return GLFW_KEY_SCROLL_LOCK;
			case SDL_SCANCODE_PAUSE:
				return GLFW_KEY_PAUSE;
			case SDL_SCANCODE_INSERT:
				return GLFW_KEY_INSERT;
			case SDL_SCANCODE_HOME:
				return GLFW_KEY_HOME;
			case SDL_SCANCODE_PAGEUP:
				return GLFW_KEY_PAGE_UP;
			case SDL_SCANCODE_DELETE:
				return GLFW_KEY_DELETE;
			case SDL_SCANCODE_END:
				return GLFW_KEY_END;
			case SDL_SCANCODE_PAGEDOWN:
				return GLFW_KEY_PAGE_DOWN;
			case SDL_SCANCODE_RIGHT:
				return GLFW_KEY_RIGHT;
			case SDL_SCANCODE_LEFT:
				return GLFW_KEY_LEFT;
			case SDL_SCANCODE_DOWN:
				return GLFW_KEY_DOWN;
			case SDL_SCANCODE_UP:
				return GLFW_KEY_UP;
			case SDL_SCANCODE_NUMLOCKCLEAR:
				return GLFW_KEY_NUM_LOCK;
			case SDL_SCANCODE_KP_DIVIDE:
				return GLFW_KEY_KP_DIVIDE;
			case SDL_SCANCODE_KP_MULTIPLY:
				return GLFW_KEY_KP_MULTIPLY;
			case SDL_SCANCODE_KP_MINUS:
				return GLFW_KEY_KP_SUBTRACT;
			case SDL_SCANCODE_KP_PLUS:
				return GLFW_KEY_KP_ADD;
			case SDL_SCANCODE_KP_ENTER:
				return GLFW_KEY_KP_ENTER;
			case SDL_SCANCODE_KP_1:
				return GLFW_KEY_KP_1;
			case SDL_SCANCODE_KP_2:
				return GLFW_KEY_KP_2;
			case SDL_SCANCODE_KP_3:
				return GLFW_KEY_KP_3;
			case SDL_SCANCODE_KP_4:
				return GLFW_KEY_KP_4;
			case SDL_SCANCODE_KP_5:
				return GLFW_KEY_KP_5;
			case SDL_SCANCODE_KP_6:
				return GLFW_KEY_KP_6;
			case SDL_SCANCODE_KP_7:
				return GLFW_KEY_KP_7;
			case SDL_SCANCODE_KP_8:
				return GLFW_KEY_KP_8;
			case SDL_SCANCODE_KP_9:
				return GLFW_KEY_KP_9;
			case SDL_SCANCODE_KP_0:
				return GLFW_KEY_KP_0;
			case SDL_SCANCODE_KP_PERIOD:
				return GLFW_KEY_KP_DECIMAL;
			case SDL_SCANCODE_KP_EQUALS:
				return GLFW_KEY_KP_EQUAL;
			case SDL_SCANCODE_LCTRL:
				return GLFW_KEY_LEFT_CONTROL;
			case SDL_SCANCODE_LSHIFT:
				return GLFW_KEY_LEFT_SHIFT;
			case SDL_SCANCODE_LALT:
				return GLFW_KEY_LEFT_ALT;
			case SDL_SCANCODE_LGUI:
				return GLFW_KEY_LEFT_SUPER;
			case SDL_SCANCODE_RCTRL:
				return GLFW_KEY_RIGHT_CONTROL;
			case SDL_SCANCODE_RSHIFT:
				return GLFW_KEY_RIGHT_SHIFT;
			case SDL_SCANCODE_RALT:
				return GLFW_KEY_RIGHT_ALT;
			case SDL_SCANCODE_RGUI:
				return GLFW_KEY_RIGHT_SUPER;
			default:
				break;
		}

		// Any other key that produces a printable character: SDL's keycode is
		// the same code point that GLFW uses.
		SDL_Keycode keycode = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);

		if (keycode >= 32 && keycode <= 126)
			return static_cast<int32_t>(keycode);

		return 0;
	}

	void send_cursor_position(float xpos, float ypos)
	{
		const int16_t vieww = Constants::Constants::get().get_viewwidth();
		const int16_t viewh = Constants::Constants::get().get_viewheight();

		// 把 SDL 绝对坐标 clamp 进视图内并始终派发：去掉旧版 x>0&&y>0 的丢弃
		//（会让左/上边缘的光标更新被吞）与右侧超限的「冻结」，确保四角/四边均与真实光标重合。
		const int16_t cx = static_cast<int16_t>(std::clamp(xpos, 0.0f, static_cast<float>(vieww - 1)));
		const int16_t cy = static_cast<int16_t>(std::clamp(ypos, 0.0f, static_cast<float>(viewh - 1)));

		UI::get().send_cursor(Point<int16_t>(cx, cy));
	}

	////////////////////////////////////////////////////////////////////////////////
	// 自绘手势光标 1:1 贴合真实光标（R28-B4c 重写）
	//
	// 系统光标由 SDL_HideCursor 隐藏，游戏画自己的手势光标（Cursor 类）。位置直接采用
	// SDL 回报的绝对鼠标坐标（窗口坐标空间＝视图空间：窗口尺寸由 check_events 同步成
	// viewwidth/height，且建窗无 SDL_WINDOW_ALLOW_HIGHDPI），不再做「倍速积分虚拟光标」。
	//
	// 旧版用 相对位移 × gain 累加并钳制到视图矩形，导致手势光标与真实光标脱钩、到右侧
	// 超限被冻结在视图右缘 —— 用户报「真实光标到最右、手势偏左很多」。现在每帧把 SDL
	// 绝对坐标 clamp 进视图内直接派发，四角/四边均与真实光标重合（尤其最右侧）。
	//
	// 注：「系统设置 → 鼠标速度」(Setting<SysOptMouseSpeed>) 原通过该积分器影响手势光标
	// 灵敏度；改 1:1 后此设置对光标位置不再生效，设置项保留落盘，后续可另作他用。
	////////////////////////////////////////////////////////////////////////////////

	namespace
	{
		// 文件级状态：不给 Window 加数据成员 —— 公共头改类布局会踩增量构建的
		// 旧 obj 坑（memory:msbuild-header-layout-stale-objs，登录阶段 100% AV）。

		void handle_mouse_motion(float x, float y, float xrel, float yrel)
		{
			// xrel/yrel 形参保留以维持 SDL_EVENT_MOUSE_MOTION 派发签名；本端只取绝对坐标。
			send_cursor_position(x, y);
		}

		////////////////////////////////////////////////////////////////////////////////
		// 「截图保存位置」真生效（B4-7）
		//
		// 触发：SCROLL LOCK（IO/UITypes/UIKeyConfig.h 已把 KeyAction::Id::SCREENSHOT 绑到它，
		// 原生帧里「截图保存位置」右侧那颗键帽画的也是 SCROLL LOCK）。
		// 回读点：Window::end() 里 flush 之后、SwapWindow 之前。
		// 目录：ui.sysopt.screenshot_path 是**下拉序号**。原生汉化表 ijl15.dll@0x2177c 起
		// 紧邻两项：0 = 「MapleStory文件夹」（可执行文件所在目录）、1 = 「桌面」；
		// 原生帧「系统设置.png」正显示「MapleStory文件夹」且注册表 soScreenShot=0，互证。
		// 与 PLAN-R28 §B4-7 的有意偏差：不新增 Graphics/Screenshot.{h,cpp}，因此不改
		// MapleStory.vcxproj（该文件与并发会话同改，冲突面更大）。
		////////////////////////////////////////////////////////////////////////////////

		bool screenshot_pending = false;

		// 落盘目录（不存在则创建）。返回空串表示失败。
		std::string screenshot_directory()
		{
			const uint8_t ordinal = Setting<SysOptScreenshotPath>::get().load();

			// SDL3：GetBasePath/GetUserFolder 返回 SDL 内部持有的借用字符串，不可 SDL_free。
			perf::mark("SHOT", "dirfn ordinal=" + std::to_string(ordinal));
			const char* root = ordinal == 1 ? SDL_GetUserFolder(SDL_FOLDER_DESKTOP) : SDL_GetBasePath();

			if (!root)
			{
				LOG(LOG_WARN, "screenshot: cannot resolve folder " << (ordinal == 1 ? "desktop" : "base")
					<< " (" << SDL_GetError() << ")");

				return "";
			}

			std::string base(root);

			// 两个 getter 都保证以分隔符结尾；去掉它，便于调用方直接拼 "\\MapleStory-…"。
			while (!base.empty() && (base.back() == '\\' || base.back() == '/'))
				base.pop_back();

			// The target is the exe base directory (or Desktop), which already exists.
			// SDL3 SDL_CreateDirectory may report failure for an existing path; treat
			// creation as best-effort and let the PNG writer surface real errors.
			SDL_CreateDirectory(base.c_str());

			perf::mark("SHOT", "dir=" + base);

			return base;
		}

		void capture_screenshot()
		{
			perf::mark("SHOT", "enter");
			const int16_t w = Constants::Constants::get().get_viewwidth();
			const int16_t h = Constants::Constants::get().get_viewheight();

			if (w <= 0 || h <= 0)
				return;

			const std::string directory = screenshot_directory();

			if (directory.empty())
				return;

			std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);

			GraphicsGL::get().read_pixels(w, h, pixels.data());

			// glReadPixels 自下而上，PNG 自上而下：整行翻转。
			std::vector<uint8_t> flipped(pixels.size());
			const size_t pitch = static_cast<size_t>(w) * 4;

			for (int16_t y = 0; y < h; y++)
				std::memcpy(flipped.data() + static_cast<size_t>(y) * pitch,
					pixels.data() + static_cast<size_t>(h - 1 - y) * pitch, pitch);

			std::time_t now = std::time(nullptr);
			std::tm local{};

#ifdef _WIN32
			localtime_s(&local, &now);
#else
			if (std::tm* ptr = std::localtime(&now))
				local = *ptr;
#endif

			char stamp[32];
			std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &local);

			const std::string path = directory + "\\MapleStory-" + stamp + ".png";

			perf::mark("SHOT", "write " + path);

			if (stbi_write_png(path.c_str(), w, h, 4, flipped.data(), static_cast<int>(pitch)))
				perf::mark("SHOT", "saved");
			else
				perf::mark("SHOT", "encode failed");
		}
	}

	std::chrono::time_point<std::chrono::steady_clock> start = ContinuousTimer::get().start();

	// 2026-12-20 根治「背包道具抓起后放不下」：
	// 旧逻辑在左键松开时先按「本次松开距上次松开 <500ms」判 doubleclick，再
	// send_cursor(false)。doubleclick 命中背包窗会无条件 remove_icon() 吞掉
	// draggedicon（UIStateGame.cpp:431-432），随后 send_cursor(false) 的 IDLE
	// 落点分支（:986-991）因图标已空而跳过 → 一次正常的「按下→拖动→松开」
	// 只要距上次点击 <500ms 就被当双击，道具放不进格子、图标黏鼠标。
	// 真正双击是「原地连点」，拖拽必然有位移。记录按下点，松开时加位移门槛：
	// 位移超过阈值即认定为拖拽，不触发 doubleclick，把松手完整交给落点逻辑。
	// 用文件级静态变量（与下方 start 同类），不改任何类布局，规避增量构建旧 obj。
	static float lbtn_down_x = 0.0f;
	static float lbtn_down_y = 0.0f;

	void send_mouse_button(const SDL_MouseButtonEvent& event)
	{
		switch (event.button)
		{
			case SDL_BUTTON_LEFT:
			{
				if (event.down)
				{
					lbtn_down_x = static_cast<float>(event.x);
					lbtn_down_y = static_cast<float>(event.y);
					UI::get().send_cursor(true);
				}
				else
				{
					auto diff_ms = ContinuousTimer::get().stop(start) / 1000;

					start = ContinuousTimer::get().start();

					const float dx = static_cast<float>(event.x) - lbtn_down_x;
					const float dy = static_cast<float>(event.y) - lbtn_down_y;
					const bool dragged = (dx * dx + dy * dy) > 25.0f; // 位移 >5px = 拖拽，非双击

					// ~system double-click window (~500ms); old 200ms was too tight.
					if (!dragged && diff_ms > 10 && diff_ms < 500)
						UI::get().doubleclick();

					UI::get().send_cursor(false);
				}

				break;
			}
			case SDL_BUTTON_RIGHT:
			{
				if (event.down)
					UI::get().rightclick();

				break;
			}
		}
	}

	namespace
	{
		// 当前本地时间，格式 yyyy-MM-dd HH:mm:ss（标题里的【当前时间】段）。
		std::string format_local_time()
		{
			std::time_t rawtime = std::time(nullptr);
			std::tm local{};

#ifdef _WIN32
			localtime_s(&local, &rawtime);
#else
			if (std::tm* ptr = std::localtime(&rawtime))
				local = *ptr;
#endif

			char buffer[32] = {};
			std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local);

			return std::string(buffer);
		}

		// 在线时长，格式 dd HH:mm:ss（标题里的【在线时长】段）。
		std::string format_duration(int64_t seconds)
		{
			int64_t days = seconds / 86400;
			int64_t hours = (seconds / 3600) % 24;
			int64_t minutes = (seconds / 60) % 60;
			int64_t secs = seconds % 60;

			char buffer[32];
			std::snprintf(buffer, sizeof(buffer), "%02lld %02lld:%02lld:%02lld", days, hours, minutes, secs);

			return std::string(buffer);
		}
	}

	Window::Window()
	{
		glwnd = nullptr;
		glcontext = nullptr;
		close_requested = false;
		opacity = 1.0f;
		opcstep = 0.0f;
		width = Constants::Constants::get().get_viewwidth();
		height = Constants::Constants::get().get_viewheight();
	}

	Window::~Window()
	{
		// 2026-12-07: 退出堆损坏(0xC0000374,两次dump实锤:SDL_DestroyWindow/SDL_Quit
		// →RtlFreeHeap释放忙块)。根因=静态单例析构期SDL内部堆状态已被部分回收，
		// 显式SDL_Quit与已销毁window/context造成重复释放。
		// 修复:销毁后立即置空(防重复),去掉SDL_Quit——进程退出OS自动回收SDL资源。
		if (glcontext) { SDL_GL_DestroyContext(glcontext); glcontext = nullptr; }
		if (glwnd) { SDL_DestroyWindow(glwnd); glwnd = nullptr; }
	}

	Error Window::init()
	{
		fullscreen = Setting<Fullscreen>::get().load();

		// 「系统设置 · 画面模式 · 窗口化模式」是 window.fullscreen 的镜像面（R28-B4b）。
		// 启动时按真实窗口样式单向回灌，保证设置窗打开时的勾与实际一致 —— 否则
		// 装机默认（window_mode=false 显示为未勾）与窗口化运行自相矛盾，
		// 用户第一次点「确定」就会在毫不知情时切全屏。ALT+回车侧已在
		// toggle_fullscreen() 里镜像，这里是另一半。
		Setting<SysOptWindowMode>::get().save(!fullscreen);

		// 声明 PerMonitorV2 DPI 感知：进程不感知时 DWM 会把整个窗口按系统显示缩放
	// 比例拉伸合成（125%/150% 下 1280x720 背板被放大 1.25x/1.5x），全画面发虚；
	// 原生 BeiDou.exe 声明了 DPI 感知故清晰。必须在 SDL_Init 之前设置。
	SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");

	if (!SDL_Init(SDL_INIT_VIDEO))
			return Error::Code::GLFW;

		// 记录桌面尺寸：check_events() / toggle_fullscreen() 用它判断是否"超出可窗口化
		// 的尺寸"。此前 MAXWIDTH/MAXHEIGHT 从未赋值（恒为 0），任何改分辨率的分支都会被
		// 判成超出上限而强制全屏；把默认分辨率改成 1280x720 后必须先补上，
		// 否则进入商城（固定 1024x768）等场景会被强制切全屏。
		const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());

		if (desktop && desktop->w > 0 && desktop->h > 0)
		{
			Configuration::get().set_max_width(static_cast<int16_t>(desktop->w));
			Configuration::get().set_max_height(static_cast<int16_t>(desktop->h));
		}

		// One window with one OpenGL context for the whole lifetime: GLEW needs a
		// current context before any GL call, and keeping the same context alive
		// means resolution and fullscreen changes never invalidate GL resources.
#ifdef USE_OPENGL_ES
		// Ask SDL for an OpenGL ES 3.0 context (the shaders are GLSL ES 1.00,
		// which a 3.0 context accepts for backward compatibility).
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
		// Desktop OpenGL: 配套 GLSL 1.20 着色器（attribute / varying / gl_FragColor）
		// 仅在兼容 profile 下可编译；core profile 会拒绝这些旧关键字，
		// 导致 GraphicsGL::init() 报 "Failed to compile vertex shader"。
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

		glwnd = SDL_CreateWindow("", width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);

		if (!glwnd)
			return Error::Code::GLFW;

		glcontext = SDL_GL_CreateContext(glwnd);

		if (!glcontext)
			return Error::Code::WINDOW;

		if (!SDL_GL_MakeCurrent(glwnd, glcontext))
			return Error::Code::WINDOW;

		if (Error error = GraphicsGL::get().init())
			return error;

		return initwindow();
	}

	void Window::apply_vsync() const
	{
		SDL_GL_SetSwapInterval(Setting<VSync>::get().load() ? 1 : 0);
	}

	void Window::sync_viewsize()
	{
		const int16_t new_width = Constants::Constants::get().get_viewwidth();
		const int16_t new_height = Constants::Constants::get().get_viewheight();

		if (width != new_width || height != new_height)
		{
			width = new_width;
			height = new_height;
			initwindow();
			LOG(LOG_INFO, "[SKIN] window synced to view " << width << "x" << height);
		}
	}

	Error Window::initwindow()
	{
		if (!glwnd)
			return Error::Code::WINDOW;

		SDL_SetWindowTitle(glwnd, Configuration::get().get_title().c_str());
		SDL_SetWindowSize(glwnd, width, height);
		SDL_SetWindowFullscreen(glwnd, fullscreen);
		// 2026-11-21 用户要求：大分辨率进入/切档后窗口要在屏幕中间居中。
		// 旧实现只 SetWindowSize、左上角固定不动 → 尺寸变大后窗口整体向右下扩张
		// （窗口中心 = 左上角 + 半宽，占屏后明显偏右下）。窗口化时每次重设尺寸后
		// 重新居中；全屏交由 SDL 全屏逻辑，不干预位置。
		if (!fullscreen)
			SDL_SetWindowPosition(glwnd, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		SDL_ShowWindow(glwnd);

		if (!SDL_GL_MakeCurrent(glwnd, glcontext))
			return Error::Code::WINDOW;

		apply_vsync();

		glViewport(0, 0, width, height);

		SDL_HideCursor();

		// 1:1 直采绝对坐标后不再有「虚拟光标累加值」需要作废（见 send_cursor_position）。

		float xpos = 0.0f;
		float ypos = 0.0f;

		SDL_GetMouseState(&xpos, &ypos);
		send_cursor_position(xpos, ypos);

		// 窗口图标只装一次。切分辨率会反复走 initwindow；旧实现每帧 stbi_load
		// Icon.png，一旦与 Constants 回写形成自反馈就会高频分配 → 0xC0000374
		//（见 docs/features/multi-resolution/evidence/crash-resize-feedback.md）。
		static bool icon_applied = false;

		if (!icon_applied)
		{
			const char* basepath = SDL_GetBasePath();

			std::string iconpath = basepath ? std::string(basepath) : std::string();
			SDL_free(const_cast<char*>(basepath));

			iconpath += "Icon.png";

			int32_t icon_width = 0;
			int32_t icon_height = 0;

			auto stbi = stbi_load(iconpath.c_str(), &icon_width, &icon_height, 0, 4);

			if (stbi == NULL)
			{
				// 缺 Icon.png 不得中止启动：此前 Windows 路径直接 MISSING_ICON
				// 返回，窗口/GL 已半初始化，进程退出静态析构常触发 0xC0000374。
				// 与 Android 一致——跳过图标，窗口照常可用。
				LOG(LOG_WARN, "Icon not found, skipping: " << iconpath
					<< " (" << (stbi_failure_reason() ? stbi_failure_reason() : "?") << ")");
				icon_applied = true;
			}
			else
			{
				SDL_Surface* icon = SDL_CreateSurfaceFrom(
					icon_width,
					icon_height,
					SDL_PIXELFORMAT_RGBA32,
					stbi,
					icon_width * 4
					);

				if (icon)
				{
					SDL_SetWindowIcon(glwnd, icon);
					SDL_DestroySurface(icon);
				}

				stbi_image_free(stbi);
				icon_applied = true;
			}
		}

		GraphicsGL::get().reinit();

		return Error::Code::NONE;
	}

	bool Window::not_closed() const
	{
		return !close_requested;
	}

	void Window::request_close()
	{
		// [退出防护] 曾几何时 close_requested 只在构造期置 false，全仓无处置 true，
		// not_closed() 恒真 —— 主循环只能靠 UI::quit() 退出。确认退出时显式置位，
		// 让 running() 的窗口门闩真正生效。
		close_requested = true;
	}

	void Window::update()
	{
		updateopc();
		update_title();
	}

	void Window::set_limit_break(int64_t value)
	{
		// 破功值（伤害上限）由服务端 LIMIT_BREAK_SYNC(0x3730) 下发，int64。
		limit_break = value;

		LOG(LOG_NETWORK, Locale::text("window.611") << limit_break);
	}

	void Window::update_title()
	{
		// 标题里的时间精确到秒，没必要每帧重建：500ms 刷新一次即可，
		// 顺带避免高频调用 SDL_SetWindowTitle。
		auto now = std::chrono::steady_clock::now();

		if (last_title_tick.time_since_epoch().count() != 0
			&& std::chrono::duration_cast<std::chrono::milliseconds>(now - last_title_tick).count() < 500)
			return;

		last_title_tick = now;

		std::string title = build_title();

		if (!glwnd || title == applied_title)
			return;

		SDL_SetWindowTitle(glwnd, title.c_str());
		applied_title = title;
	}

	std::string Window::build_title()
	{
		// 基础标题：Configuration::TITLE（"XiaoYE MS v0.0.1"）。
		std::string title = Configuration::get().get_title();

		const Player& player = Stage::get().get_player();
		const CharStats& stats = player.get_stats();
		int32_t cid = player.get_oid();

		// 在线时长从"角色上线"开始计时：换角色或退回登录界面（无角色）时重置。
		if (cid > 0)
		{
			if (cid != title_cid)
			{
				title_cid = cid;
				online_since = std::chrono::steady_clock::now();
				online_timing = true;
			}
		}
		else
		{
			title_cid = 0;
			online_timing = false;
		}

		// 【角色id-角色名】
		if (cid > 0)
		{
			title += "【";
			title += std::to_string(cid);
			title += "-";
			title += stats.get_name();
			title += "】";
		}

		// 【职业id-职业中文名】：中文名取 String/Skill.img/<职业id>/bookName
		// （与技能册一致，随数据语言），取不到时退回 Job 的英文名。
		uint16_t jobid = stats.get_job().get_id();

		if (jobid > 0)
		{
			std::string jobname = JobData::get(jobid).get_name();

			if (jobname.empty())
				jobname = stats.get_job().get_name();

			title += "【";
			title += std::to_string(jobid);
			title += "-";
			title += jobname;
			title += "】";
		}

		// 【破功值：x】：服务端未同步前（limit_break < 0）不显示该段。
		if (limit_break >= 0)
		{
			title += Locale::text("window.691");
			title += std::to_string(limit_break);
			title += "】";
		}

		// 【实时 FPS/延迟】：FPS 取 end() 的帧计数在 500ms 节流窗内折算；
		// 延迟读内核 TCP 平滑 RTT（Windows: WSAIoctl(SIO_TCP_INFO)，
		// POSIX: getsockopt(TCP_INFO)）。未连接/系统不支持/Asio 桩时显示
		// "--"。标题是性能仪器（Wave P 首批），常驻显示——同参考端 ijl15
		// 的标题惯例，不加开关。
		{
			auto now = std::chrono::steady_clock::now();

			if (perf_fps_since.time_since_epoch().count() == 0)
				perf_fps_since = now;

			int64_t win_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
				now - perf_fps_since).count();

			if (win_ms >= 400)
			{
				perf_fps = static_cast<int>(perf_frames * 1000 / (win_ms > 0 ? win_ms : 1));
				perf_frames = 0;
				perf_fps_since = now;
			}

			title += "【FPS:" + std::to_string(perf_fps);

			uint64_t rtt_us = 0;
			if (Session::get().tcp_rtt_us(rtt_us))
				title += Locale::text("window.721") + std::to_string(rtt_us / 1000) + "ms";
			else
				title += Locale::text("window.723");

			title += "】";
		}

		// 【当前时间：yyyy-MM-dd HH:mm:ss】
		title += Locale::text("window.729");
		title += format_local_time();
		title += "】";

		// 【在线时长：dd HH:mm:ss】
		if (online_timing)
		{
			int64_t elapsed = std::chrono::duration_cast<std::chrono::seconds>(
				std::chrono::steady_clock::now() - online_since
				).count();

			title += Locale::text("window.740");
			title += format_duration(elapsed);
			title += "】";
		}

		return title;
	}

	void Window::updateopc()
	{
		if (opcstep != 0.0f)
		{
			opacity += opcstep;

			if (opacity >= 1.0f)
			{
				opacity = 1.0f;
				opcstep = 0.0f;
			}
			else if (opacity <= 0.0f)
			{
				opacity = 0.0f;
				opcstep = -opcstep;

				try
				{
					fadeprocedure();
				}
				catch (...)
				{
					// 装图异常必须揭开黑罩，否则永久黑屏+BGM。
					// [商城黑屏根治] fadeout 回调普遍先 lock GL 再 load，异常若发生在
					// unlock 之前（Stage::load / change_state 抛错），只揭黑罩仍会因
					// GraphicsGL::draw 的 `if (locked) return` 永久黑屏。这里无条件
					// 补 unlock，与三条正常退出路径的显式 unlock 形成幂等双保险。
					GraphicsGL::get().unlock();
					opacity = 1.0f;
					opcstep = 0.0f;
					throw;
				}

				opacity = 1.0f;
				opcstep = 0.0f;
			}
		}
	}

	void Window::poll_events()
	{
		SDL_Event event;

		while (SDL_PollEvent(&event))
		{
			switch (event.type)
			{
				case SDL_EVENT_QUIT:
				case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
					// Same behaviour as the old close callback: hand the request
					// to the UI (which opens the quit confirmation) and keep
					// running instead of tearing the window down.
					UI::get().send_close();
					break;
				case SDL_EVENT_KEY_DOWN:
				case SDL_EVENT_KEY_UP:
				{
					int32_t keycode = glfw_key_from_scancode(event.key.scancode);

					if (event.type == SDL_EVENT_KEY_DOWN)
						input_events++;

					if (keycode != 0)
					{
						// 第二轮 P1：SDL3 的 KEY_DOWN 对长按会带 repeat=true。
						// 道具/技能/宏热键由 UI::send_key 的 one-shot 守卫统一吞；
						// 这里只把 repeat 的 KEY_DOWN 仍当 pressed 传给 UI（保持移动/方向键
						// 等连续语义），真正的去重在 UI.cpp:323 一带按 mapping.type 精准处理。
						UI::get().send_key(keycode, event.type == SDL_EVENT_KEY_DOWN);
					}

					break;
				}
				case SDL_EVENT_MOUSE_BUTTON_DOWN:
				case SDL_EVENT_MOUSE_BUTTON_UP:
					if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
						input_events++;

					send_mouse_button(event.button);
					break;
				case SDL_EVENT_MOUSE_MOTION:
					handle_mouse_motion(event.motion.x, event.motion.y, event.motion.xrel, event.motion.yrel);
					break;
				case SDL_EVENT_MOUSE_WHEEL:
					UI::get().send_scroll(event.wheel.y);
					break;
				case SDL_EVENT_WINDOW_RESIZED:
				case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				{
					// 窗口创建时没有 SDL_WINDOW_RESIZABLE（见 init() 的 SDL_CreateWindow），
					// 用户拖不动边框；这两个事件只可能来自 initwindow() 自己的
					// SDL_SetWindowSize。把事件尺寸回写 Constants 会与 check_events 构成
					// 自反馈：每帧 initwindow → stbi_load / operator new 高频分配，
					// 1440×900 档实测 6 秒内 0xC0000374 堆损坏崩溃（两次 dump 栈一致）。
					// 视口只由 Constants → check_events → initwindow 单向驱动。
					// 将来要支持手动拖边框：先加 SDL_WINDOW_RESIZABLE，再只在事件尺寸
					// 与私有 width/height 不同时回写，避免把主动切档当成用户 resize。
					break;
				}
#ifdef __ANDROID__
				case SDL_EVENT_FINGER_DOWN:
				{
					input_events++;

					// 触屏坐标归一到 [0,1]，必须按当前视口 Constants 换算；旧代码用
					// Window 私有 width/height，分辨率切换后两者可能失步导致命中错位。
					float fx = event.tfinger.x * static_cast<float>(Constants::Constants::get().get_viewwidth());
					float fy = event.tfinger.y * static_cast<float>(Constants::Constants::get().get_viewheight());
					send_cursor_position(fx, fy);
					UI::get().send_cursor(true);
					break;
				}
				case SDL_EVENT_FINGER_MOTION:
				{
					float fx = event.tfinger.x * static_cast<float>(Constants::Constants::get().get_viewwidth());
					float fy = event.tfinger.y * static_cast<float>(Constants::Constants::get().get_viewheight());
					send_cursor_position(fx, fy);
					break;
				}
				case SDL_EVENT_FINGER_UP:
				{
					float fx = event.tfinger.x * static_cast<float>(Constants::Constants::get().get_viewwidth());
					float fy = event.tfinger.y * static_cast<float>(Constants::Constants::get().get_viewheight());
					send_cursor_position(fx, fy);
					UI::get().send_cursor(false);
					break;
				}
#endif
				case SDL_EVENT_TEXT_INPUT:
				{
					// Desktop + Android: composed text from IME / soft keyboard.
					// Requires start_text_input() while a Textfield is focused.
					if (event.text.text && event.text.text[0])
					{
						// [IME] 提交上屏：先清组合态再插入最终文字。
						UI::get().send_composition("", 0, 0);
						UI::get().send_text(event.text.text);
					}
					break;
				}
				case SDL_EVENT_TEXT_EDITING:
				{
					// [IME] 组合中预编辑文字（拼音/注音选字过程）：显示但不提交。
					const char* txt = event.edit.text ? event.edit.text : "";
					UI::get().send_composition(txt, event.edit.start, event.edit.length);
					break;
				}
				case SDL_EVENT_WINDOW_FOCUS_GAINED:
				case SDL_EVENT_WINDOW_FOCUS_LOST:
					// Defer to sync_audio_focus(): event order at startup is unreliable
					// (LOST without a later GAINED leaves BGM permanently muted).
					break;
				default:
					break;
			}
		}

		sync_audio_focus();
	}

	void Window::sync_audio_focus()
	{
		if (!glwnd)
			return;

		const bool focused = (SDL_GetWindowFlags(glwnd) & SDL_WINDOW_INPUT_FOCUS) != 0;
		static int last_focused = -1;

		if (static_cast<int>(focused) == last_focused)
			return;

		last_focused = focused ? 1 : 0;
		UI::get().send_focus(last_focused);
	}

	void Window::begin_ascii_text_input(int16_t rect_x, int16_t rect_y, int16_t rect_w, int16_t rect_h)
	{
		if (!glwnd)
			return;
		// 2026-12-02 IME 全局修复：告诉 SDL 输入区域屏幕坐标，中文候选框才会浮在
		// 输入框附近而不是被全屏 OpenGL 窗口遮挡/错位。focus_textfield 传入绝对 bounds。
		if (rect_w > 0 && rect_h > 0)
		{
			SDL_Rect r{ rect_x, rect_y, rect_w, rect_h };
			SDL_SetTextInputArea(glwnd, &r, 0);
		}

#ifdef __ANDROID__
		// Soft keyboard / composed text on mobile.
		if (!SDL_TextInputActive(glwnd))
			SDL_StartTextInput(glwnd);
#elif defined(_WIN32)
		// Desktop uses the system IME for composed text (CJK search etc.).
		// UI::send_key already skips KeyType::TEXT while text_input_active(),
		// so all text (ASCII + CJK) arrives via SDL_EVENT_TEXT_INPUT with no
		// double-insert. The FreeType glyph cache renders CJK, so the old
		// "invisible text" concern no longer applies.
		if (!SDL_TextInputActive(glwnd))
			SDL_StartTextInput(glwnd);

		ime_suppressed = false;
		ime_context = nullptr;
#else
		if (SDL_TextInputActive(glwnd))
			SDL_StopTextInput(glwnd);
#endif
	}

	void Window::end_ascii_text_input()
	{
		if (!glwnd)
			return;

#ifdef __ANDROID__
		if (SDL_TextInputActive(glwnd))
			SDL_StopTextInput(glwnd);
#elif defined(_WIN32)
		if (SDL_TextInputActive(glwnd))
			SDL_StopTextInput(glwnd);

		ime_suppressed = false;
		ime_context = nullptr;
#endif
	}

	bool Window::text_input_active() const
	{
		return glwnd && SDL_TextInputActive(glwnd);
	}

	void Window::check_events()
	{
		// SysOpt 排队的视口必须在这里落 Constants：本函数早于 UI::update，
		// 这样 initwindow/reinit（清 atlas）发生在 StatusBar 重建之前。
		// 登录 / 全屏商城态禁止落地：只持久化 game_*，等进图或退出商城再恢复。
		if (UI::get().allows_realtime_resolution()
			&& ResolutionTiers::apply_deferred_viewsize())
		{
			// 游戏内切档：同步刷新背景平铺（A+C 方案）。
			Stage::get().on_viewport_changed();
			LOG(LOG_INFO, "[MR] Window applied deferred viewport "
				<< Constants::Constants::get().get_viewwidth() << "x"
				<< Constants::Constants::get().get_viewheight());
		}
		else if (!UI::get().allows_realtime_resolution()
			&& ResolutionTiers::deferred_pending)
		{
			ResolutionTiers::clear_deferred_viewsize();
			LOG(LOG_INFO, "[MR] dropped deferred viewport (state not GAME)");
		}

		const int16_t new_width = Constants::Constants::get().get_viewwidth();
		const int16_t new_height = Constants::Constants::get().get_viewheight();

		if (width != new_width || height != new_height)
		{
			width = new_width;
			height = new_height;

			// 旧门禁 new_width >= max_width → fullscreen=true 与「超桌面回落」冲突：
			// 档位合法性已在 Util/ResolutionTiers::resolve_game_size 里校验完毕，
			// 这里只按用户选择建窗，不强制全屏、不改写 window.fullscreen。
			initwindow();
		}

		poll_events();

		// 2026-12-07: 推进地图名过场动画。
		GraphicsGL::get().update_map_name();
	}

	void Window::begin() const
	{
		GraphicsGL::get().clearscene();
	}

	void Window::end() const
	{
		GraphicsGL::get().flush(opacity);

		// 标题 FPS 采样：每个 SwapWindow 即一个渲染帧。build_title 的 500ms
		// 节流窗把它折算成 FPS 后清零，本处只负责 +1（两条字段见 Window.h）。
		++perf_frames;
		if (perf_fps_since.time_since_epoch().count() == 0)
			perf_fps_since = std::chrono::steady_clock::now();

		// 截图必须在 SwapWindow 之前回读：那时后台缓冲就是刚画完的这一帧。
		if (screenshot_pending)
		{
			perf::mark("SHOT", "consume");
			screenshot_pending = false;
			capture_screenshot();
		}

		SDL_GL_SwapWindow(glwnd);
	}

	void Window::request_screenshot()
	{
		perf::mark("SHOT", "pending");
		screenshot_pending = true;
	}

	void Window::fadeout(float step, std::function<void()> fadeproc)
	{
		opcstep = -step;
		fadeprocedure = fadeproc;
	}

	void Window::setclipboard(const std::string& text) const
	{
		SDL_SetClipboardText(text.c_str());
	}

	std::string Window::getclipboard() const
	{
		const char* text = SDL_GetClipboardText();

		if (!text)
			return "";

		std::string result = text;
		SDL_free(const_cast<char*>(text));

		return result;
	}

	void Window::toggle_fullscreen()
	{
		int16_t max_width = Configuration::get().get_max_width();
		int16_t max_height = Configuration::get().get_max_height();

		// 旧 `<` 门禁会让「档位恰好等于桌面尺寸」时 ALT+回车失效（如 1920×1080 档）。
		// 档位超过桌面已由 Util/ResolutionTiers::resolve_game_size 拒绝/回落，
		// 这里只需保证不越界，因此放宽为 `<=`。
		if (width <= max_width && height <= max_height)
		{
			fullscreen = !fullscreen;
			Setting<Fullscreen>::get().save(fullscreen);
			// 「系统设置 · 画面模式 · 窗口化模式」与 window.fullscreen 是同一件事的两面。
			// 这里单向镜像，保证 ALT+回车切完之后，下次打开系统设置窗看到的勾是对的。
			Setting<SysOptWindowMode>::get().save(!fullscreen);
			Configuration::get().save();

			initwindow();
			poll_events();
		}
	}

	bool Window::is_fullscreen() const
	{
		return fullscreen;
	}

	void Window::set_fullscreen(bool target)
	{
		if (fullscreen == target)
			return;

		// 复用 toggle 的尺寸门禁与落盘/镜像逻辑，避免出现第二条切换路径。
		toggle_fullscreen();
	}
}
