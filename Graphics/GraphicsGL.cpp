//////////////////////////////////////////////////////////////////////////////////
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
//////////////////////////////////////////////////////////////////////////////////
#include "GraphicsGL.h"
#include "Utf8.h"
#include <cmath>

#include "../Configuration.h"
#include "../Data/ItemData.h"
#include "../Data/SkillData.h"
#include "../MapleStory.h"
#include "../IO/Window.h"
#include "../Util/Resource/ImgSource.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 2026-12-13 方案B：把FreeType位图转成tight 0/255字节数组供GL_RED上传。
		// MONO(pixel_mode=FT_PIXEL_MODE_MONO)：每行按bit打包(1字节=8像素)，逐bit解包；
		// 其它(8bit灰阶)：pitch去padding后按阈值二值化。产出统一为1bit硬边字模，
		// 观感≈079预烘焙位图字模（无抗锯齿灰边）。
		std::vector<unsigned char> glyph_to_tight(FT_Bitmap& bitmap, GLshort w, GLshort h)
		{
			std::vector<unsigned char> tight;
			if (!bitmap.buffer || w <= 0 || h <= 0)
				return tight;
			tight.resize(static_cast<size_t>(w) * static_cast<size_t>(h));
			const int pitch = bitmap.pitch;
			if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
			{
				for (GLshort row = 0; row < h; ++row)
				{
					const unsigned char* src = (pitch > 0)
						? (bitmap.buffer + row * pitch)
						: (bitmap.buffer + (h - 1 - row) * (-pitch));
					for (GLshort col = 0; col < w; ++col)
					{
						const unsigned char bit = (src[col >> 3] >> (7 - (col & 7))) & 1;
						tight[static_cast<size_t>(row) * w + col] = bit ? 255 : 0;
					}
				}
			}
			else
			{
				for (GLshort row = 0; row < h; ++row)
				{
					const unsigned char* src = (pitch > 0)
						? (bitmap.buffer + row * pitch)
						: (bitmap.buffer + (h - 1 - row) * (-pitch));
					for (GLshort col = 0; col < w; ++col)
						tight[static_cast<size_t>(row) * w + col] = src[col] >= 128 ? 255 : 0;
				}
			}
			return tight;
		}
	}

	GraphicsGL::GraphicsGL()
	{
		locked = false;
		atlas_clear_pending = false;

		// 长跑治理：批渲染 quad 缓冲预留容量，避免每帧 push_back 触发的
		// 反复 realloc（首帧后容量稳定，消除分配抖动 → 帧率更稳）。
		quads.reserve(4096);

		VWIDTH = Constants::Constants::get().get_viewwidth();
		VHEIGHT = Constants::Constants::get().get_viewheight();
		SCREEN = Rectangle<int16_t>(0, VWIDTH, 0, VHEIGHT);
	}

	Error GraphicsGL::init()
	{
		// Setup parameters
		// ----------------
		const char* vertexShaderSource =
			"#version 120\n"
			"attribute vec4 coord;"
			"attribute vec4 color;"
			"varying vec2 texpos;"
			"varying vec4 colormod;"
			"uniform vec2 screensize;"
			"uniform int yoffset;"

			"void main(void)"
			"{"
			"	float x = -1.0 + coord.x * 2.0 / screensize.x;"
			"	float y = 1.0 - (coord.y + yoffset) * 2.0 / screensize.y;"
			"   gl_Position = vec4(x, y, 0.0, 1.0);"
			"	texpos = coord.zw;"
			"	colormod = color;"
			"}";

		const char* fragmentShaderSource =
			"#version 120\n"
			"varying vec2 texpos;"
			"varying vec4 colormod;"
			"uniform sampler2D texture;"
			"uniform vec2 atlassize;"
			"uniform int fontregion;"

			"void main(void)"
			"{"
			"	if (texpos.y == 0)"
			"	{"
			"		gl_FragColor = colormod;"
			"	}"
			"	else if (texpos.y <= fontregion)"
			"	{"
			"		gl_FragColor = vec4(1, 1, 1, texture2D(texture, texpos / atlassize).r) * colormod;"
			"	}"
			"	else"
			"	{"
			"		gl_FragColor = texture2D(texture, texpos / atlassize) * colormod;"
			"	}"
			"}";

		const GLsizei bufSize = 512;

		GLint success;
		GLchar infoLog[bufSize];

		// Initialize and configure
		// ------------------------
		LOG(LOG_INFO, "Using OpenGL " << glGetString(GL_VERSION));
#ifdef USE_OPENGL_ES
		// GLES has no GLEW loader: the driver exports every core function we use.
#else
		if (GLenum error = glewInit())
			return Error(Error::Code::GLEW, (const char*)glewGetErrorString(error));

		LOG(LOG_INFO, "Using GLEW " << glewGetString(GLEW_VERSION));
#endif

		if (FT_Init_FreeType(&ftlibrary))
			return Error::Code::FREETYPE;

		FT_Int ftmajor;
		FT_Int ftminor;
		FT_Int ftpatch;

		FT_Library_Version(ftlibrary, &ftmajor, &ftminor, &ftpatch);

		LOG(LOG_INFO, "Using FreeType " << ftmajor << "." << ftminor << "." << ftpatch);

		// Build and compile our shader program
		// ------------------------------------

		// Vertex Shader
		GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
		glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
		glCompileShader(vertexShader);

		// Check for shader compile errors
		glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);

		if (success != GL_TRUE)
		{
			glGetShaderInfoLog(vertexShader, bufSize, NULL, infoLog);

			return Error(Error::Code::VERTEX_SHADER, infoLog);
		}

		// Fragment Shader
		GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
		glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
		glCompileShader(fragmentShader);

		// Check for shader compile errors
		glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);

		if (success != GL_TRUE)
		{
			glGetShaderInfoLog(fragmentShader, bufSize, NULL, infoLog);

			return Error(Error::Code::FRAGMENT_SHADER, infoLog);
		}

		// Link Shaders
		shaderProgram = glCreateProgram();
		glAttachShader(shaderProgram, vertexShader);
		glAttachShader(shaderProgram, fragmentShader);
		glLinkProgram(shaderProgram);

		// Check for linking errors
		glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);

		if (success != GL_TRUE)
		{
			glGetProgramInfoLog(shaderProgram, bufSize, NULL, infoLog);

			return Error(Error::Code::SHADER_PROGRAM_LINK, infoLog);
		}

		// Validate Program
		glValidateProgram(shaderProgram);

		// Check for validation errors
		glGetProgramiv(shaderProgram, GL_VALIDATE_STATUS, &success);

		if (success != GL_TRUE)
		{
			glGetProgramInfoLog(shaderProgram, bufSize, NULL, infoLog);

			return Error(Error::Code::SHADER_PROGRAM_VALID, infoLog);
		}

		glDeleteShader(vertexShader);
		glDeleteShader(fragmentShader);

		attribute_coord = glGetAttribLocation(shaderProgram, "coord");
		attribute_color = glGetAttribLocation(shaderProgram, "color");
		uniform_texture = glGetUniformLocation(shaderProgram, "texture");
		uniform_atlassize = glGetUniformLocation(shaderProgram, "atlassize");
		uniform_screensize = glGetUniformLocation(shaderProgram, "screensize");
		uniform_yoffset = glGetUniformLocation(shaderProgram, "yoffset");
		uniform_fontregion = glGetUniformLocation(shaderProgram, "fontregion");

		if (attribute_coord == -1 || attribute_color == -1 || uniform_texture == -1 || uniform_atlassize == -1 || uniform_screensize == -1 || uniform_yoffset == -1)
			return Error::Code::SHADER_VARS;

		// Vertex Buffer Object
		glGenBuffers(1, &VBO);
		glGenBuffers(1, &EBO);

		glGenTextures(1, &atlas);
		glBindTexture(GL_TEXTURE_2D, atlas);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLASW, ATLASH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

		// 径向渐变纹理：中心 alpha=255 → 边缘 alpha=0，smoothstep 平滑衰减，
		// 采样线性过滤保证光晕边缘无矩形、无硬边（灯光/月光/角色光共用）。
		// 生成径向渐变纹理：soft=false 原 smoothstep（月光等既有调用），
		// soft=true 核心集中 + 长尾淡出 a=(1-d)^2（路灯，避免大片中等亮度硬圆盘）。
		auto make_glow_texture = [&](GLuint& id, bool soft)
		{
			glGenTextures(1, &id);
			glBindTexture(GL_TEXTURE_2D, id);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			const int n = GLOW_TEX_SIZE;
			std::vector<uint8_t> px(static_cast<size_t>(n) * n * 4, 0);
			const float c = (n - 1) * 0.5f;
			for (int y = 0; y < n; y++)
			{
				for (int x = 0; x < n; x++)
				{
					const float dx = (x - c) / c;
					const float dy = (y - c) / c;
					const float d = std::sqrt(dx * dx + dy * dy); // 0 中心 .. 1 边缘（对角≈1.41）
					float a = 1.0f - d;
					if (a < 0.0f) a = 0.0f;
					if (soft)
					{
						// 长尾衰减：中心亮、向外快速变暗但拖一条柔和长尾。
						a = a * a;
					}
					else
					{
						// smoothstep：中段变化快、两端平缓。
						a = a * a * (3.0f - 2.0f * a);
					}
					// RGB 也写渐变值：flush 绘制时临时把 fontregion 设为 0，
					// 统一走 shader 的 texture2D(rgba)*colormod 分支，RGB×A 双重衰减更柔。
					const uint8_t av = static_cast<uint8_t>(a * 255.0f + 0.5f);
					const size_t i = (static_cast<size_t>(y) * n + x) * 4;
					px[i + 0] = av; px[i + 1] = av; px[i + 2] = av;
					px[i + 3] = av;
				}
			}
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
		};
		make_glow_texture(glow_texture_id, false);
		make_glow_texture(glow_soft_id, true);
		glBindTexture(GL_TEXTURE_2D, atlas); // 还原，后续字体/资源照常用 atlas

		fontborder.set_y(1);

		const std::string FONT_NORMAL = Setting<FontPathNormal>().get().load();
		const std::string FONT_BOLD = Setting<FontPathBold>().get().load();

		if (FONT_NORMAL.empty() || FONT_BOLD.empty())
			return Error::Code::FONT_PATH;

		const char* FONT_NORMAL_STR = FONT_NORMAL.c_str();
		const char* FONT_BOLD_STR = FONT_BOLD.c_str();

		addfont(FONT_NORMAL_STR, Text::Font::A11M, 0, 11);
		addfont(FONT_BOLD_STR, Text::Font::A11B, 0, 11);
		addfont(FONT_NORMAL_STR, Text::Font::A12M, 0, 12);
		addfont(FONT_BOLD_STR, Text::Font::A12B, 0, 12);
		addfont(FONT_NORMAL_STR, Text::Font::A13M, 0, 13);
		addfont(FONT_BOLD_STR, Text::Font::A13B, 0, 13);
		addfont(FONT_NORMAL_STR, Text::Font::A14M, 0, 14);
		addfont(FONT_BOLD_STR, Text::Font::A14B, 0, 14);
		addfont(FONT_NORMAL_STR, Text::Font::A15M, 0, 15);
		addfont(FONT_BOLD_STR, Text::Font::A15B, 0, 15);
		addfont(FONT_NORMAL_STR, Text::Font::A18M, 0, 18);
		addfont(FONT_BOLD_STR, Text::Font::A18B, 0, 18);
		// 游戏时间 HUD 字体：22px（2026-11-23 用户要求从 44 缩小一半）。
		addfont(FONT_NORMAL_STR, Text::Font::A22M, 0, 22);
		// A44M 保留加载（NUM_FONTS 循环按满槽遍历，留空 face 有崩溃风险）。
		addfont(FONT_NORMAL_STR, Text::Font::A44M, 0, 44);

		// 2026-12-13 双face: 备用字体(装备tooltip点阵face), 空则禁用。
		const std::string FONT_ALT = Setting<FontPathAlt>().get().load();
		if (!FONT_ALT.empty())
		{
			const char* ALT = FONT_ALT.c_str();
			addfont(ALT, Text::Font::A11M, 0, 11, true);
			addfont(ALT, Text::Font::A11B, 0, 11, true);
			addfont(ALT, Text::Font::A12M, 0, 12, true);
			addfont(ALT, Text::Font::A12B, 0, 12, true);
			addfont(ALT, Text::Font::A13M, 0, 13, true);
			addfont(ALT, Text::Font::A13B, 0, 13, true);
			addfont(ALT, Text::Font::A14M, 0, 14, true);
			addfont(ALT, Text::Font::A14B, 0, 14, true);
			addfont(ALT, Text::Font::A15M, 0, 15, true);
			addfont(ALT, Text::Font::A15B, 0, 15, true);
			addfont(ALT, Text::Font::A18M, 0, 18, true);
			addfont(ALT, Text::Font::A18B, 0, 18, true);
			addfont(ALT, Text::Font::A22M, 0, 22, true);
			addfont(ALT, Text::Font::A44M, 0, 44, true);
			has_alt_font = true;
		}

		// 预留 CJK 字形区（每字体一块 WIDE_BLOCK²，紧跟 ASCII 条带之下），
		// 并把总字体条带高度计入 fontymax——位图打包从 border=(0,fontymax)
		// 起，逐出机制不会回收该保留区。
		const GLshort wide_origin_y = static_cast<GLshort>(fontborder.y() + fontymax);
		fontymax = static_cast<GLshort>(fontborder.y() + fontymax + WIDE_ROW_SPAN);

		for (uint8_t fid = 0; fid < Text::Font::NUM_FONTS; ++fid)
		{
			fonts[fid].wide_x = static_cast<GLshort>((fid % (ATLASW / WIDE_BLOCK)) * WIDE_BLOCK);
			fonts[fid].wide_y = wide_origin_y;
		}

		// 位图打包必须从字体区下方开始。若 border 仍为 (0,0)，后续 UI 贴图会
		// 覆盖 FreeType 字形，且被 shader 当成字体（只用 .r）→ 登录输入乱码、
		// charInfo 等底板「看不见」。clearinternal/unload_atlas 才会设 border，
		// 冷启动若不触发它们就会踩坑。
		border = Point<GLshort>(0, fontymax);
		yrange = Range<GLshort>();

		leftovers = QuadTree<size_t, Leftover>(
			[](const Leftover& first, const Leftover& second)
			{
				bool width_comparison = first.width() >= second.width();
				bool height_comparison = first.height() >= second.height();

				if (width_comparison && height_comparison)
					return QuadTree<size_t, Leftover>::Direction::RIGHT;
				else if (width_comparison)
					return QuadTree<size_t, Leftover>::Direction::DOWN;
				else if (height_comparison)
					return QuadTree<size_t, Leftover>::Direction::UP;
				else
					return QuadTree<size_t, Leftover>::Direction::LEFT;
			}
		);

		return Error::Code::NONE;
	}

	bool GraphicsGL::addfont(const char* name, Text::Font id, FT_UInt pixelw, FT_UInt pixelh, bool alt)
	{
		Font& target_font = alt ? fonts_alt[id] : fonts[id];
		FT_Face face;

		if (FT_New_Face(ftlibrary, name, 0, &face))
			return false;

		// 必须显式选 Unicode charmap：若 face 默认 charmap 是 Mac Roman/Latin 等，
		// FT_Load_Char 对 CJK 码点查不到字形 → get_wide_glyph 每个字都渲染成
		// 同一个 .notdef 方块（实测表现为「新手」→「ÆÆ」乱码）。
		FT_Select_Charmap(face, FT_ENCODING_UNICODE);

		if (FT_Set_Pixel_Sizes(face, pixelw, pixelh))
			return false;
		// 2026-12-13: 优先选字体内置点阵strike(simsun ppem 10/11/12/14)。
		// FT_Set_Pixel_Sizes只设可缩放尺寸不会自动用strike→矢量灰边糊。
		// 遍历available_sizes选最接近pixelh的strike;无strike字体(思源/Arial)保持矢量。
		if (face->num_fixed_sizes > 0)
		{
			int best = -1, best_diff = 1000;
			for (int si = 0; si < face->num_fixed_sizes; ++si)
			{
				int sppem = static_cast<int>(face->available_sizes[si].y_ppem >> 6);
				if (sppem <= 0) continue;
				int diff = sppem > static_cast<int>(pixelh) ? sppem - static_cast<int>(pixelh)
					: static_cast<int>(pixelh) - sppem;
				if (diff < best_diff) { best_diff = diff; best = si; }
			}
			if (best >= 0) FT_Select_Size(face, best);
		}

		FT_GlyphSlot g = face->glyph;

		GLshort width = 0;
		GLshort height = 0;

		for (uint8_t c = 32; c < 128; c++)
		{
			if (FT_Load_Char(face, c, FT_LOAD_RENDER))
				continue;

			GLshort w = static_cast<GLshort>(g->bitmap.width);
			GLshort h = static_cast<GLshort>(g->bitmap.rows);

			width += w;

			if (h > height)
				height = h;
		}

		if (fontborder.x() + width > ATLASW)
		{
			fontborder.set_x(0);
			fontborder.set_y(fontymax);
			fontymax = 0;
		}

		GLshort x = fontborder.x();
		GLshort y = fontborder.y();

		fontborder.shift_x(width);

		if (height > fontymax)
			fontymax = height;

		target_font = Font(width, height);

		GLshort ox = x;
		GLshort oy = y;

		for (uint8_t c = 32; c < 128; c++)
		{
			if (FT_Load_Char(face, c, FT_LOAD_RENDER))
				continue;

			GLshort ax = static_cast<GLshort>(g->advance.x >> 6);
			GLshort ay = static_cast<GLshort>(g->advance.y >> 6);
			GLshort l = static_cast<GLshort>(g->bitmap_left);
			GLshort t = static_cast<GLshort>(g->bitmap_top);
			GLshort w = static_cast<GLshort>(g->bitmap.width);
			GLshort h = static_cast<GLshort>(g->bitmap.rows);

			// FreeType pitch 常大于 width（行对齐）；窄字形（*、i、l）不按 pitch
			// 上传会串行成白勾/短横。pitch 以字节计，GL_RED 下 1px=1B。
			// 2026-12-13 方案B：1bit单色字模(079位图字观感)，mono逐bit解包后上传。
			const std::vector<unsigned char> tight = glyph_to_tight(g->bitmap, w, h);
			const unsigned char* pixels = tight.empty() ? nullptr : tight.data();

			if (pixels && w > 0 && h > 0)
				glTexSubImage2D(GL_TEXTURE_2D, 0, ox, oy, w, h, GL_RED, GL_UNSIGNED_BYTE, pixels);

			Offset offset = Offset(ox, oy, w, h);
			target_font.chars[c] = { ax, ay, w, h, l, t, offset };

			ox += w;
		}

		// face 不释放（与旧行为一致——原实现也未 Done），供 CJK 字形按需生成。
		target_font.face = face;

		// R27-B1b：空文字的墨迹兜底用数字 '0' 的 bitmap_top（现场探测，非手抄表）。
		// 真实一行的墨迹顶由本行最高字形决定，见 glyph_bt / get_ink_offset。
		target_font.bt_short = fonts[id].chars['0'].bt;

		return true;
	}

	int16_t GraphicsGL::get_linespace(Text::Font id) const
	{
		return fonts[id].linespace();
	}

	GLshort GraphicsGL::glyph_bt(Font& font, uint32_t codepoint)
	{
		if (codepoint < 128)
			return font.chars[codepoint].bt;

		// 已经上传过就直接用绘制路径认的那份度量，保证「量到的 == 画出来的」。
		auto cached = font.wide.find(codepoint);

		if (cached != font.wide.end())
			return cached->second.bt;

		auto probed = font.bt_probe.find(codepoint);

		if (probed != font.bt_probe.end())
			return probed->second;

		GLshort bt = 0;

		// 没有 face（addfont 走的是非 Windows 位图字体）时只能什么都不量，
		// 交给 bt_short 兜底；直接 FT_Get_Char_Index(nullptr) 会崩。
		// 缺字（索引 0 = .notdef）同理：绘制路径整字不画，这里必须按「无墨」
		// 参与最大值，不能把方块的高度算进来。两种情况都照旧写进缓存，
		// 免得每帧重探。
		if (font.face && FT_Get_Char_Index(font.face, codepoint) != 0)
		{
			// 只取度量、不写图集（图集可能正处于 lock 状态）；与 get_wide_glyph
			// 同一个 FT_Load_Char(..., FT_LOAD_RENDER)，bitmap_top 必然一致。
			if (!FT_Load_Char(font.face, codepoint, FT_LOAD_RENDER))
				bt = static_cast<GLshort>(font.face->glyph->bitmap_top);
		}

		font.bt_probe.emplace(codepoint, bt);

		return bt;
	}

	int16_t GraphicsGL::get_ink_offset(Text::Font id, const std::string& text)
	{
		Font& font = fonts[id];
		GLshort maxbt = font.bt_short;
		size_t pos = 0;

		while (pos < text.size())
		{
			size_t consumed = 1;
			const uint32_t cp = utf8_next(text.c_str(), pos, text.size(), consumed);

			pos += consumed;

			if (cp == 0)
				continue;

			const GLshort bt = glyph_bt(font, cp);

			if (bt > maxbt)
				maxbt = bt;
		}

		return static_cast<int16_t>(font.linespace() - maxbt);
	}

	const GraphicsGL::Font::Char* GraphicsGL::get_wide_glyph(Font& font, uint32_t codepoint)
	{
		auto found = font.wide.find(codepoint);

		if (found != font.wide.end())
			return &found->second;

		if (!font.face || font.wide_full || locked)
			return nullptr;

		// 缺字保护：字形索引 0 = .notdef（方块）。字体无该码点时直接跳过，
		// 否则所有缺字都会画成同一个方块（用户看到的「ÆÆ」乱码）。
		if (FT_Get_Char_Index(font.face, codepoint) == 0)
			return nullptr;

		FT_GlyphSlot g = font.face->glyph;

		if (FT_Load_Char(font.face, codepoint, FT_LOAD_RENDER))
			return nullptr;

		GLshort ax = static_cast<GLshort>(g->advance.x >> 6);
		GLshort ay = static_cast<GLshort>(g->advance.y >> 6);
		GLshort l = static_cast<GLshort>(g->bitmap_left);
		GLshort t = static_cast<GLshort>(g->bitmap_top);
		GLshort w = static_cast<GLshort>(g->bitmap.width);
		GLshort h = static_cast<GLshort>(g->bitmap.rows);

		if (w > WIDE_CELL || h > WIDE_CELL)
		{
			// 超出单元格（字号过大/畸形字形）：只占位不再重试。
			font.wide_full = true;
			return nullptr;
		}

		size_t slot = font.wide.size();

		if (slot >= static_cast<size_t>(WIDE_COLS) * WIDE_ROWS)
		{
			font.wide_full = true;
			return nullptr;
		}

		GLshort gx = static_cast<GLshort>(font.wide_x + (slot % WIDE_COLS) * WIDE_CELL);
		GLshort gy = static_cast<GLshort>(font.wide_y + (slot / WIDE_COLS) * WIDE_CELL);

		// pitch 处理与 addfont 相同：FreeType 行对齐字节，窄字形须去 padding。
		// 2026-12-13 方案B：CJK字模同样1bit单色化。
		const std::vector<unsigned char> tight = glyph_to_tight(g->bitmap, w, h);
		const unsigned char* pixels = tight.empty() ? nullptr : tight.data();

		if (pixels && w > 0 && h > 0)
			glTexSubImage2D(GL_TEXTURE_2D, 0, gx, gy, w, h, GL_RED, GL_UNSIGNED_BYTE, pixels);

		auto& stored = font.wide.emplace(
			codepoint,
			Font::Char{ ax, ay, w, h, l, t, Offset(gx, gy, w, h) }
		).first->second;

		return &stored;
	}

	void GraphicsGL::reinit()
	{
		int32_t new_width = Constants::Constants::get().get_viewwidth();
		int32_t new_height = Constants::Constants::get().get_viewheight();

		// Only wipe the atlas when the logical view size changes. Calling
		// clearinternal() on every reinit (e.g. initwindow from check_events
		// during SetField) discarded map tiles uploaded in Stage::load while
		// GL was still locked — BGM already playing, screen black, then the
		// first unlocked frames re-uploaded the whole map and starved the pump.
		const bool size_changed = (VWIDTH != new_width || VHEIGHT != new_height);

		if (size_changed)
		{
			VWIDTH = new_width;
			VHEIGHT = new_height;
			SCREEN = Rectangle<int16_t>(0, VWIDTH, 0, VHEIGHT);
		}

		glUseProgram(shaderProgram);

		glUniform1i(uniform_fontregion, fontymax);
		glUniform2f(uniform_atlassize, ATLASW, ATLASH);
		glUniform2f(uniform_screensize, VWIDTH, VHEIGHT);

		glBindBuffer(GL_ARRAY_BUFFER, VBO);
		glVertexAttribPointer(attribute_coord, 4, GL_SHORT, GL_FALSE, sizeof(Quad::Vertex), 0);
		glVertexAttribPointer(attribute_color, 4, GL_FLOAT, GL_FALSE, sizeof(Quad::Vertex), (const void*)8);

		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		glBindTexture(GL_TEXTURE_2D, atlas);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

		if (size_changed)
			clearinternal();
	}

	void GraphicsGL::clearinternal()
	{
		// 未锁定且本帧已有待绘 quad：延到 clearscene，避免已入队 UV 失效。
		// 锁定装图（SetField/Stage::load）时必须立刻回收——否则 atlas 满后
		// 持续返回 nulloffset，表现为黑屏+BGM、主线程像未响应。
		if (!quads.empty() && !locked)
		{
			atlas_clear_pending = true;
			return;
		}

		quads.clear();
		border = Point<GLshort>(0, fontymax);
		yrange = Range<GLshort>();

		offsets.clear();
		leftovers.clear();
		rlid = 1;
		wasted = 0;
		atlas_clear_pending = false;
	}

	void GraphicsGL::clear()
	{
		size_t used = ATLASW * border.y() + border.x() * yrange.second();
		double usedpercent = static_cast<double>(used) / (ATLASW * ATLASH);
		atlas_used_percent = usedpercent;

		// Soft threshold: reclaim atlas when packing pressure is high.
		// Coarse eviction (full reset) doubles as LRU under atlas packing constraints.
		if (usedpercent > 60.0)
			clearinternal();
	}

	void GraphicsGL::unload_atlas()
	{
		LOG(LOG_INFO, "[PERF] unload_atlas");
		// 换图路径：允许强制清空（此时不应仍持有跨图的 draw 队列）。
		quads.clear();
		atlas_clear_pending = false;
		border = Point<GLshort>(0, fontymax);
		yrange = Range<GLshort>();
		offsets.clear();
		leftovers.clear();
		rlid = 1;
		wasted = 0;
		atlas_used_percent = 0.0;
	}

	double GraphicsGL::atlas_usage_percent() const noexcept
	{
		return atlas_used_percent;
	}

	void GraphicsGL::trim()
	{
		// 长跑治理：quads 批缓冲容量远大于当前用量时收缩，释放残留容量。
		// 不丢当前帧数据（仅 shrink_to_fit 空闲容量）。阈值留余量避免抖动。
		if (quads.capacity() > quads.size() + 4096)
			quads.shrink_to_fit();
	}

	void GraphicsGL::addbitmap(const nl::bitmap& bmp)
	{
		getoffset(bmp);
	}

	const GraphicsGL::Offset& GraphicsGL::getoffset(const nl::bitmap& bmp)
	{
		// [DBG-GO] 联调诊断桩：闭环后不再落文件（no-op），保留以便将来联调。
		auto dbggo = [](const std::string&) {};

		static uint32_t atlas_use_tick = 0;
		++atlas_use_tick;

		size_t id = bmp.id();
		auto offiter = offsets.find(id);

		if (offiter != offsets.end())
		{
			Offset& cached = offiter->second;

			// 陈旧条目自愈：bitmap id 是数据指针，片头卷轴等大量临时位图释放后
			// 堆地址会被新位图复用 → 同 id 指到旧图集区域 → 把别人的像素（窄字形列/
			// 其他贴图）拉伸画出来 = 页面上的竖条纹/错贴「白云」。尺寸对不上即重传。
			if (cached.right - cached.left != static_cast<GLshort>(bmp.width())
				|| cached.bottom - cached.top != static_cast<GLshort>(bmp.height()))
			{
				// 陈旧 id 复用：尺寸不符则丢缓存并重传（不再落 atlas_dbg.log）。
				offsets.erase(offiter);
			}
			else
			{
				cached.last_use = atlas_use_tick;
				return cached;
			}
		}

		GLshort x = 0;
		GLshort y = 0;
		GLshort width = bmp.width();
		GLshort height = bmp.height();

		dbggo(std::string("go:size w=") + std::to_string(width) +
			" h=" + std::to_string(height));

		if (width <= 0 || height <= 0)
			return nulloffset;

		if (!bmp.data())
			return nulloffset;

		// Atlas is 8192². Reject only what physically cannot pack — do NOT use
		// the miniMap 2048 soft-cap here: map backdrops (e.g. 1280x2540) must
		// upload or Stage draws nothing while BGM still plays (black screen).
		// Oversized miniMap canvases are gated in UIMiniMap before Texture().
		if (width > ATLASW || height > ATLASH)
		{
			LOG(LOG_WARN, "[GL] bitmap exceeds atlas " << width << "x" << height);
			return nulloffset;
		}

		// 未锁定且上一帧请求了回收：本帧仍有 quad 时跳过上传，等 clearscene。
		if (atlas_clear_pending && !quads.empty() && !locked)
			return nulloffset;

		Leftover value = Leftover(x, y, width, height);

		dbggo("go:pre-findnode");

		size_t lid = leftovers.findnode(
			value,
			[](const Leftover& val, const Leftover& leaf)
			{
				return val.width() <= leaf.width() && val.height() <= leaf.height();
			}
		);

		dbggo(std::string("go:findnode-done lid=") + std::to_string(lid));

		if (lid > 0)
		{
			const Leftover& leftover = leftovers[lid];

			x = leftover.left;
			y = leftover.top;

			GLshort width_delta = leftover.width() - width;
			GLshort height_delta = leftover.height() - height;

			leftovers.erase(lid);

			wasted -= width * height;

			if (width_delta >= MINLOSIZE && height_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x + width, y + height, width_delta, height_delta));
				rlid++;

				if (width >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x, y + height, width, height_delta));
					rlid++;
				}

				if (height >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x + width, y, width_delta, height));
					rlid++;
				}
			}
			else if (width_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x + width, y, width_delta, height + height_delta));
				rlid++;
			}
			else if (height_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x, y + height, width + width_delta, height_delta));
				rlid++;
			}
		}
		else
		{
			if (border.x() + width > ATLASW)
			{
				border.set_x(0);
				border.shift_y(yrange.second());

				if (border.y() + height > ATLASH)
				{
					clearinternal();

					// 帧内无法立刻回收：本图本帧跳过，下一帧 clearscene 后重传。
					if (atlas_clear_pending)
						return nulloffset;
				}
				else
					yrange = Range<GLshort>();
			}

			x = border.x();
			y = border.y();

			border.shift_x(width);

			if (height > yrange.second())
			{
				if (x >= MINLOSIZE && height - yrange.second() >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(0, yrange.first(), x, height - yrange.second()));
					rlid++;
				}

				wasted += x * (height - yrange.second());

				yrange = Range<int16_t>(y + height, height);
			}
			else if (height < yrange.first() - y)
			{
				if (width >= MINLOSIZE && yrange.first() - y - height >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x, y + height, width, yrange.first() - y - height));
					rlid++;
				}

				wasted += width * (yrange.first() - y - height);
			}
		}

#if LOG_LEVEL >= LOG_TRACE
		size_t used = ATLASW * border.y() + border.x() * yrange.second();

		double usedpercent = static_cast<double>(used) / (ATLASW * ATLASH);
		double wastedpercent = static_cast<double>(wasted) / used;

		LOG(LOG_TRACE, "Used: [" << usedpercent << "] Wasted: [" << wastedpercent << "]");
#endif

		dbggo("go:pre-data");

#ifdef USE_OPENGL_ES
		// GLES core has no GL_BGRA; convert BGRA -> RGBA on the fly.
		{
			const uint8_t* src = reinterpret_cast<const uint8_t*>(bmp.data());
			std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
			for (size_t p = 0; p < rgba.size(); p += 4)
			{
				rgba[p + 0] = src[p + 2];
				rgba[p + 1] = src[p + 1];
				rgba[p + 2] = src[p + 0];
				rgba[p + 3] = src[p + 3];
			}
			glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		}
#else
		glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_BGRA, GL_UNSIGNED_BYTE, bmp.data());
#endif

		auto& inserted = offsets.emplace(
			std::piecewise_construct,
			std::forward_as_tuple(id),
			std::forward_as_tuple(x, y, width, height)
		).first->second;
		inserted.last_use = atlas_use_tick;

		// Keep the window responsive while a burst of bitmaps fills the atlas
		// (Stage::load tile upload / enter-game). Pump every 2 inserts, or on
		// any wide/tall upload.
		static uint32_t atlas_insert_since_pump = 0;
		++atlas_insert_since_pump;

		if (atlas_insert_since_pump >= 2 || width > 256 || height > 256)
		{
			atlas_insert_since_pump = 0;
			Window::get().poll_events();
		}

		return inserted;
	}

	// 分层夜色：合并 tint 栈（前置声明，定义在 drawscreenmultiply 之后）。
	static Color combined_tint(const std::vector<Color>& stack);

	void GraphicsGL::draw(const nl::bitmap& bmp, const Rectangle<int16_t>& rect, const Range<int16_t>& vertical, const Range<int16_t>& horizontal, const Color& color, float angle)
	{
		if (locked)
			return;

		if (color.invisible())
			return;

		if (!rect.overlaps(SCREEN))
			return;

		Offset offset = getoffset(bmp);

		// 上传失败（无数据/超大/图集回收挂起）时绝不发 quad：nulloffset 的 UV
		// 恒为 (0,0)-(0,0)，会把图集左上角（字体区）采样成一块实心/花屏矩形。
		// 直接跳过，等下一帧重传（实心填充走 drawrectangle/drawscreenfill，
		// 不经过本函数，不受影响）。
		if (&offset == &nulloffset)
			return;

		offset.top += vertical.first();
		offset.bottom -= vertical.second();
		offset.left += horizontal.first();
		offset.right -= horizontal.second();

		// 分层夜色：场景 sprite quad 乘当前 tint（alpha 保留）。UI/粒子不走此函数。
		const Color tinted = tint_stack.empty() ? color : color * combined_tint(tint_stack);
		quads.emplace_back(
			rect.left() + horizontal.first(),
			rect.right() - horizontal.second(),
			rect.top() + vertical.first(),
			rect.bottom() - vertical.second(),
			offset, tinted, angle
		);
	}

	Text::Layout GraphicsGL::createlayout(const std::string& text, Text::Font id, Text::Alignment alignment, Color::Name color, int16_t maxwidth, bool formatted, int16_t line_adj, int face)
	{
		size_t length = text.length();

		if (length == 0)
			return Text::Layout();

		Font& used_font = (face == 1 && has_alt_font) ? fonts_alt[id] : fonts[id];
		LayoutBuilder builder(id, used_font, alignment, color, maxwidth, formatted, line_adj);

		const char* p_text = text.c_str();

		size_t first = 0;
		size_t offset = 0;

		while (offset < length)
		{
			// \r \n 必须进分词集合：网络送来的 NPC 正文里断行是真 0x0D/0x0A 字节
			// （WZ 串才是字面量 "\r\n"，由 case '\\' 处理）。旧集合里没有它们，
			// 整段正文被当成一个词连着画过去，控制字符本身宽度为 0 又什么都不画，
			// 于是多行脚本挤成一行。
			size_t last = text.find_first_of(" \\#\t\r\n", offset + 1);

			if (last == std::string::npos)
				last = length;

			first = builder.add(p_text, first, offset, last);
			offset = last;
		}

		return builder.finish(first, offset);
	}

	GraphicsGL::LayoutBuilder::LayoutBuilder(Text::Font id, const Font& f, Text::Alignment a, Color::Name c, int16_t mw, bool fm, int16_t la) : fontid(id), font(f), alignment(a), color(c), maxwidth(mw), formatted(fm), line_adj(la)
	{
		ax = 0;
		ay = font.linespace();
		width = 0;
		endy = 0;
		line_max_h = 0;
		line_has_icon = false;
		pending_icon_tex = Texture();
		pending_icon_underlay = Texture();
		pending_icon_w = 0;
		pending_icon_h = 0;
		has_pending_icon = false;

		if (maxwidth == 0)
			maxwidth = 800;
	}

	size_t GraphicsGL::LayoutBuilder::add(const char* text, size_t prev, size_t first, size_t last)
	{
		if (first == last)
			return prev;

		Text::Font last_font = fontid;
		Color::Name last_color = color;
		size_t skip = 0;
		bool linebreak = false;
		bool placed_icon = false;

		if (formatted)
		{
			size_t next_char = first + 1;
			char c = text[next_char];

			switch (text[first])
			{
				case '\\':
				{
					if (next_char < last)
					{
						switch (c)
						{
							// \r\n - Moves down a line
							case 'rn':
							case 'RN':
							{
								// TODO: How is this treated differently than the single versions?
								skip += 4;
								break;
							}
							// \n - New line
							case 'n':
							case 'N':
							{
								linebreak = true;
								skip += 2;
								break;
							}
							// \r - Return carriage
							case 'r':
							case 'R':
							{
								linebreak = ax > 0;
								skip += 2;
								break;
							}
							// \b - Backwards
							case 'b':
							{
								// TODO: What is this?
								skip += 2;
								break;
							}
							default:
							{
								single_console::log_message("[GraphicsGL::LayoutBuilder::add] Unknown format: [" + std::to_string(c) + "]");
								break;
							}
						}
					}

					break;
				}
				case '#':
				{
					if (next_char < last)
					{
						switch (c)
						{
							// #b - Blue text
							case 'b':
							{
								color = Color::Name::BLUE;
								skip += 2;
								break;
							}
							// #B[%]# - 进度条（IDA enum12→type2；pool 1374=UI/Login.img/Notice/Loading/bar/%d）
							case 'B':
							{
								int16_t iw = 0;
								placed_icon = try_parse_progress_bar(text, first, last, skip, iw);

								if (!placed_icon)
									skip += 2;
								break;
							}
							// #c - 橙色（format_text 已把 #c<id># 展开为 #c + 持有数）
							case 'c':
							{
								color = Color::Name::ORANGE;
								skip += 2;
								break;
							}
							// #d - Purple text
							case 'd':
							{
								// TODO: Need to get the proper color
								color = Color::Name::VIOLET;

								skip += 2;
								break;
							}
							// #e - Bold text
							case 'e':
							case 'E':
							{
								switch (last_font)
								{
									case Text::Font::A11M:
										fontid = Text::Font::A11B;
										break;
									case Text::Font::A12M:
										fontid = Text::Font::A12B;
										break;
									case Text::Font::A13M:
										fontid = Text::Font::A13B;
										break;
									case Text::Font::A18M:
										fontid = Text::Font::A18B;
										break;
									default:
										single_console::log_message("[GraphicsGL::LayoutBuilder::add] Unknown Text::Font: [" + std::to_string(last_font) + "]");
										break;
								}

								skip += 2;
								break;
							}
							// #f[path]# / #F[path]# - WZ 路径图（IDA enum10/11 → type2）
							case 'f':
							case 'F':
							{
								int16_t iw = 0;
								placed_icon = try_parse_path_icon(text, first, last, skip, iw);

								if (!placed_icon)
									skip += 2;
								break;
							}
							// #g - Green text
							case 'g':
							{
								// TODO: Need to get the proper color
								color = Color::Name::GREEN;

								skip += 2;
								break;
							}
							// TODO: Is there a space between the h and ending # or not?
							// #h # - Shows the name of the player
							case 'h':
							{
								// TODO: Needs implemented
								skip += 2;
								break;
							}
							// #i[id]# - Shows a picture of the given item
							case 'i':
							{
								int16_t iw = 0;
								placed_icon = try_parse_item_icon(text, first, last, skip, iw);

								if (!placed_icon)
									skip += 2;
								break;
							}
							// #k - Black text
							case 'k':
							{
								color = Color::Name::DARKGREY;
								skip += 2;
								break;
							}
							// #l - Ends the list of items in the selection
							case 'l':
							{
								// TODO: Needs implemented
								skip += 2;
								break;
							}
							// #L[number]# - Starts a selection for the number of items given
							case 'L':
							{
								// TODO: Needs implemented
								skip += 2;
								break;
							}
							// #m[id]# - 地图名：由 UINpcTalk::format_text 展开（IDA case17 + mapName）
							case 'm':
							{
								skip += 2;
								break;
							}
							// #n - Normal text (Removes bold)
							case 'n':
							case 'N':
							{
								switch (last_font)
								{
									case Text::Font::A11B:
										fontid = Text::Font::A11M;
										break;
									case Text::Font::A12B:
										fontid = Text::Font::A12M;
										break;
									case Text::Font::A13B:
										fontid = Text::Font::A13M;
										break;
									case Text::Font::A18B:
										fontid = Text::Font::A18M;
										break;
									default:
										single_console::log_message("[GraphicsGL::LayoutBuilder::add] Unknown Text::Font: [" + std::to_string(last_font) + "]");
										break;
								}

								skip += 2;
								break;
							}
							// #o[id]# - 怪物名：由 UINpcTalk::format_text 展开（IDA case17 'o'）
							case 'o':
							{
								skip += 2;
								break;
							}
							// #p[id]# - Shows the name of the given NPC
							case 'p':
							{
								// TODO: Needs implemented
								skip += 2;
								break;
							}
							// #q[id]# - 技能名：由 UINpcTalk::format_text 展开（IDA case17）
							case 'q':
							{
								// 若仍落到布局器（展开失败），至少吃掉 `#q`，避免残片。
								skip += 2;
								break;
							}
							// #r - Red text
							case 'r':
							{
								color = Color::Name::RED;
								skip += 2;
								break;
							}
							// #s[id]# - 技能 icon（IDA enum9 → type1，与 #i 同行内排版）
							case 's':
							{
								int16_t iw = 0;
								placed_icon = try_parse_skill_icon(text, first, last, skip, iw);

								if (!placed_icon)
									skip += 2;
								break;
							}
							// #t[id]#
							// #z[id]#
							// Shows the name of the given item
							// TODO: Are these the same?
							case 't':
							case 'z':
							{
								// TODO: Needs implemented
								skip += 2;
								break;
							}
							// #v[id]# - Shows a picture of the given item
							// IDA sub_9A2DE0：'i'→enum7、'v'→enum8，case 7/8 同 type1 同 icon 路径
							case 'v':
							{
								int16_t iw = 0;
								placed_icon = try_parse_item_icon(text, first, last, skip, iw);

								if (!placed_icon)
									skip += 2;
								break;
							}
							// 单独闭合 `#`（createlayout 把 `#i123#` 拆成 `#i123` + `#`）
							case '#':
							{
								skip += 1;
								break;
							}
							// #x[id]# - 由 format_text 展开（命中 +N / 未命中 N%）
							case 'x':
							{
								skip += 2;
								break;
							}
							default:
							{
								// 未知 `#X`：至少吃掉 `#`，避免闭合符/残片被当正文画出来。
								skip += 1;
								single_console::log_message("[GraphicsGL::LayoutBuilder::add] Unknown format: [" + std::to_string(c) + "]");
								break;
							}
						}
					}
					else
					{
						// 文本以孤立 `#` 结尾：吞掉，不画。
						skip += 1;
					}

					break;
				}
				// \t - Tab (4 spaces)
				case '\t':
				{
					ax += font.chars[' '].ax * 4; // 累加而非赋值：赋值会把整行已有笔位清成 4 空格宽，\t 之后的列全部叠回行首
						// （9900001 三列菜单/标题缩进失效的根因）。词推进循环里 skip 已把 \t 字节跳过，
						// 这里是笔位推进的唯一来源，故必须累加。
					skip++;
					break;
				}
				// 真 0x0D - 回车断行
				case '\r':
				{
					// \r\n 只算一处断行：这里把紧随其后的 \n 一并吃掉（text 取自
					// c_str()，first+1 至多是终止符，一定可读），否则同一处会断两次、
					// 正文之间凭空多出一行空高。
					const bool crlf = text[first + 1] == '\n';

					linebreak = crlf || ax > 0;
					skip = crlf ? 2 : 1;
					break;
				}
				// 真 0x0A - 换行断行
				case '\n':
				{
					// 词起点已经越过本字节 ⇒ 前一个 \r 已在这处断过，不能再断第二次。
					// 这里保持 skip=0：控制字符没生成过字形（addfont 只填 32..127），
					// 推进量为 0，不会额外顶开笔位，但 advances 仍按字节补齐。
					if (prev <= first)
					{
						linebreak = true;
						skip = 1;
					}
					break;
				}
			}
		}

		int16_t wordwidth = 0;

		// 图标令牌：折行宽度用 canvas 宽（IDA v46[8]=GetWidth），不计量数字残片。
		if (placed_icon && has_pending_icon)
		{
			wordwidth = pending_icon_w;
		}
		else if (!linebreak && !placed_icon)
		{
			// 逐**字符**（不是逐字节）累加宽度：中文一个字符 3 字节，旧实现只认 32..127，
			// 于是整段中文对 wordwidth 的贡献恒为 0 —— 长中文文本只溢出不换行。
			// 拆分点 i 现在必然落在码点边界上，不会再出现"半个汉字被拆到下一行"。
			for (size_t i = first; i < last; )
			{
				size_t consumed = 1;
				const unsigned char uc = static_cast<unsigned char>(text[i]);

				wordwidth += measure(text, i, last, consumed);

				if (wordwidth > maxwidth)
				{
					// 单个字符就已经超宽：没有可分的位置，接受溢出。
					// （旧条件 last - first == 1 只覆盖单字节，多字节会原地无限递归。）
					if (i == first)
					{
						return last;
					}
					else
					{
						prev = add(text, prev, first, i);
						return add(text, prev, i, last);
					}
				}

				i += consumed;
			}
		}

		bool newword = skip > 0;
		bool newline = linebreak || ax + wordwidth > maxwidth;

		if (newword || newline)
			add_word(prev, first, last_font, last_color);

		if (newline)
		{
			add_line();

			endy = ay;
			ax = 0;

			// IDA sub_9A2D01/9A2D95：本行有图标时行高 = max(h,16)，行距 +2；
			// 纯文本行保持既有 linespace / line_adj（宋体度量已对齐 NPC 对话）。
			if (line_has_icon)
			{
				const int16_t h = line_max_h < 16 ? 16 : line_max_h;
				ay = static_cast<int16_t>(ay + h + 2);
			}
			else
			{
				ay += font.linespace();

				if (lines.size() > 0)
					ay -= line_adj;
			}

			line_max_h = 0;
			line_has_icon = false;
		}

		// 折行完成后落图标（与正文共用 newline 刷新的 ax/行号）。
		if (has_pending_icon)
		{
			if (pending_icon_w > 0)
			{
				icons.push_back({
					lines.size(), ax, pending_icon_w, pending_icon_h,
					pending_icon_tex, pending_icon_underlay
				});

				if (pending_icon_h > line_max_h)
					line_max_h = pending_icon_h;

				line_has_icon = true;
			}

			pending_icon_tex = Texture();
			pending_icon_underlay = Texture();
			has_pending_icon = false;
		}

		// advances 按**字节**索引（Textfield 的光标用 advance(byte) 定位），所以一个
		// 多字节字符要占 consumed 个槽位，且它们都记同一个笔位起点：指针落在半个字上
		// 也不会跳位。推进量改走 measure()，与 drawtext 画每个字形时累加的 ax 同源。
		for (size_t pos = first; pos < last; )
		{
			size_t consumed = 1;
			const int16_t ch_adv = measure(text, pos, last, consumed);

			for (size_t k = 0; k < consumed; k++)
				advances.push_back(ax);

			if (pos < first + skip || newline && static_cast<unsigned char>(text[pos]) == ' ')
			{
				pos += consumed;
				continue;
			}

			ax += ch_adv;

			if (width < ax)
				width = ax;

			pos += consumed;
		}

		// 图标跳过了字宽累加，在此按 canvas 宽推进笔位。
		if (placed_icon && pending_icon_w > 0)
		{
			// pending 已清空；用刚刚写入的最后一个 icon
			if (!icons.empty())
			{
				ax = static_cast<int16_t>(ax + icons.back().width);

				if (width < ax)
					width = ax;
			}

			pending_icon_w = 0;
		}

		if (newword || newline)
			return first + skip;
		else
			return prev;
	}

	int16_t GraphicsGL::LayoutBuilder::measure(const char* text, size_t pos, size_t last, size_t& consumed) const
	{
		const uint32_t cp = utf8_next(text, pos, last, consumed);

		if (cp == 0)
			return 0;
		if (cp < 128)
			{
			// \t 制表位：原生按 4 空格计宽（add() 里 tab 分支注释）。
			// 旧实现对 '\t' 落在 chars[9] 默认 0，导致用 \t 排版的 #L 选项列被压成
			// 0 宽、多列文字互相重叠（如拍卖行 9900001 的三列菜单）。
			if (cp == '\t')
				return font.chars[' '].ax * 4;
			return font.chars[cp].ax;
		}

		return wide_advance(cp);
	}

	int16_t GraphicsGL::LayoutBuilder::wide_advance(uint32_t codepoint) const
	{
		// 已经生成过字形就直接用它自己的推进量 —— 绘制路径累加的就是这个数。
		auto cached = font.wide.find(codepoint);

		if (cached != font.wide.end())
			return cached->second.ax;

		if (!font.face)
			return font.chars[' '].ax;	// 没有 face（非 Windows 字体）：退回旧的空格宽

		// 只取度量、不渲染位图：布局可能在图集锁定期间跑，那时 get_wide_glyph 会直接拒绝。
		// 用与 addfont/get_wide_glyph 同一个表达式（advance.x >> 6），FT_LOAD_RENDER 相比
		// FT_LOAD_DEFAULT 只多生成位图，不改推进量 ⇒ 量出来的和画出来的必然相等。
		const FT_UInt gindex = FT_Get_Char_Index(font.face, codepoint);

		if (gindex == 0)
			return 0;	// 字体里没这个字：绘制同样什么都不画，不能凭空留宽

		if (FT_Load_Glyph(font.face, gindex, FT_LOAD_DEFAULT))
			return 0;

		return static_cast<int16_t>(font.face->glyph->advance.x >> 6);
	}

	Text::Layout GraphicsGL::LayoutBuilder::finish(size_t first, size_t last)
	{
		add_word(first, last, fontid, color);
		add_line();

		advances.push_back(ax);

		// 首行大图标抬高了 line_y 时，布局高度跟到行盒底（IDA max_h 下限 16）。
		int16_t layout_h = ay;

		if (!lines.empty() && lines.back().position.y() > layout_h)
			layout_h = lines.back().position.y();

		return Text::Layout(lines, advances, icons, width, layout_h, ax, endy);
	}

	void GraphicsGL::LayoutBuilder::add_word(size_t word_first, size_t word_last, Text::Font word_font, Color::Name word_color)
	{
		words.push_back({ word_first, word_last, word_font, word_color });
	}

	void GraphicsGL::LayoutBuilder::add_line()
	{
		int16_t line_x = 0;
		int16_t line_y = ay;

		// 首行大图标：IDA 行盒顶从 0 起、底对齐 max_h；本仓 ay 初值是 linespace，
		// 若不抬基线，图标顶会伸到文本原点上方（evidence 预留项）。
		if (line_has_icon && lines.empty())
		{
			const int16_t h = line_max_h < 16 ? 16 : line_max_h;

			if (line_y < h)
				line_y = h;
		}

		switch (alignment)
		{
			case Text::Alignment::CENTER:
				line_x -= ax / 2;
				break;
			case Text::Alignment::RIGHT:
				line_x -= ax;
				break;
		}

		lines.push_back({ words, { line_x, line_y } });
		words.clear();
	}

	void GraphicsGL::LayoutBuilder::set_pending_icon(const Texture& tex, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		set_pending_icon(tex, Texture(), first, last, skip, out_w);
	}

	void GraphicsGL::LayoutBuilder::set_pending_icon(const Texture& tex, const Texture& underlay, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		const int16_t iw = tex ? tex.width() : 0;
		const int16_t ih = tex ? tex.height() : 0;

		pending_icon_tex = tex;
		pending_icon_underlay = underlay;
		pending_icon_w = iw;
		pending_icon_h = ih;
		has_pending_icon = true;
		out_w = iw;
		skip = last - first;
	}

	bool GraphicsGL::LayoutBuilder::try_parse_item_icon(const char* text, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		// createlayout 把 `#i2000000#` 切成 first→`#i2000000`、last→闭合 `#`。
		// IDA sub_9A262F：atoi(token+2)；sub_5D3BD8(...,1,0) 取 info/icon（非 iconRaw）。
		out_w = 0;

		if (last < first + 2)
			return false;

		int32_t item_id = 0;
		bool any_digit = false;

		for (size_t p = first + 2; p < last; ++p)
		{
			const char ch = text[p];

			if (ch < '0' || ch > '9')
				return false;

			any_digit = true;
			const int32_t next = item_id * 10 + (ch - '0');

			if (next < item_id)
				return false;

			item_id = next;
		}

		if (!any_digit || item_id <= 0)
			return false;

		// 无效道具仍吞令牌（宽 0）以免数字残片。
		set_pending_icon(ItemData::get(item_id).get_icon(false), first, last, skip, out_w);
		return true;
	}

	bool GraphicsGL::LayoutBuilder::try_parse_skill_icon(const char* text, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		// IDA case9：atoi(token+2) → CSkillInfo；icon canvas + GetWidth/Height；*elem=1。
		out_w = 0;

		if (last < first + 2)
			return false;

		int32_t skill_id = 0;
		bool any_digit = false;

		for (size_t p = first + 2; p < last; ++p)
		{
			const char ch = text[p];

			if (ch < '0' || ch > '9')
				return false;

			any_digit = true;
			const int32_t next = skill_id * 10 + (ch - '0');

			if (next < skill_id)
				return false;

			skill_id = next;
		}

		if (!any_digit || skill_id <= 0)
			return false;

		set_pending_icon(SkillData::get(skill_id).get_icon(SkillData::Icon::NORMAL), first, last, skip, out_w);
		return true;
	}

	bool GraphicsGL::LayoutBuilder::try_parse_path_icon(const char* text, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		// IDA case10/11：*elem=2；路径 = token+2（如 UI/UIWindow.img/QuestIcon/7/0）；
		// IWzProperty 解析后取 canvas 宽高。本仓按根名映射 nl::nx::* 再 resolve。
		out_w = 0;

		if (last < first + 2)
			return false;

		const std::string path(text + first + 2, text + last);

		if (path.empty())
			return false;

#ifdef USE_NX
		const size_t slash = path.find('/');

		if (slash == std::string::npos || slash == 0)
			return false;

		const std::string root = path.substr(0, slash);
		const std::string rest = path.substr(slash + 1);
		nl::node base;

		if (root == "UI")
			base = nl::nx::UI;
		else if (root == "Effect")
			base = nl::nx::Effect;
		else if (root == "Item")
			base = nl::nx::Item;
		else if (root == "Skill")
			base = nl::nx::Skill;
		else if (root == "Skill001")
			base = nl::nx::Skill001;
		else if (root == "Skill002")
			base = nl::nx::Skill002;
		else if (root == "Skill003")
			base = nl::nx::Skill003;
		else if (root == "Map")
			base = nl::nx::Map;
		else if (root == "Map001")
			base = nl::nx::Map001;
		else if (root == "Map002")
			base = nl::nx::Map002;
		else if (root == "Etc")
			base = nl::nx::Etc;
		else if (root == "Character")
			base = nl::nx::Character;
		else if (root == "Npc")
			base = nl::nx::Npc;
		else if (root == "Mob")
			base = nl::nx::Mob;
		else if (root == "Quest")
			base = nl::nx::Quest;
		else if (root == "String")
			base = nl::nx::String;
		else if (root == "TamingMob")
			base = nl::nx::TamingMob;
		else if (root == "Reactor")
			base = nl::nx::Reactor;
		else if (root == "Morph")
			base = nl::nx::Morph;

		Texture tex;

		// P-B 兜底：Mob/Npc 改为按当前图聚合，跨图路径（脚本/道具描述图标）可能
		// 不在当前图里。base.resolve 落空时，用隔离查询直读对应 .img。
		nl::node node;
		if (base)
			node = base.resolve(rest);
		if (!node && (root == "Mob" || root == "Npc"))
		{
			size_t imgend = rest.find_first_of("/\\");
			std::string imgkey = imgend == std::string::npos ? rest : rest.substr(0, imgend);
			nl::node qroot = res::ImgSource::ensure_entity_query(root.c_str(), imgkey);
			node = (imgend == std::string::npos) ? qroot : qroot.resolve(rest.substr(imgend + 1));
		}

		if (node)
		{
			// 部分脚本路径停在目录上；尝试帧 "0"。
			if (node.data_type() != nl::node::type::bitmap)
			{
				if (nl::node frame0 = node["0"])
					node = frame0;
			}

			tex = Texture(node);
		}

		// 解析失败也吞令牌（宽 0），避免路径残片进正文。
		set_pending_icon(tex, first, last, skip, out_w);
		return true;
#else
		(void)text;
		(void)first;
		(void)last;
		(void)skip;
		return false;
#endif
	}

	bool GraphicsGL::LayoutBuilder::try_parse_progress_bar(const char* text, size_t first, size_t last, size_t& skip, int16_t& out_w)
	{
		// IDA case12（'B'→enum12 @ sub_99DD54）：*elem=2；atoi(body) 钳 [10,100]；
		// pool 1374 = UI/Login.img/Notice/Loading/bar/%d。
		// 原生双层（asm 0x99E85D..0x99ED07）：
		//   1) Create canvas，Copy bar/10（底）α=255/mode3
		//   2) Copy bar/(pct/10-1)（分段帧 0..9）α=255/mode3
		// idiv 余数（pct%10）未写入——分段粒度为 10%。
		out_w = 0;

		if (last < first + 2)
			return false;

		int32_t pct = 0;
		bool any_digit = false;

		for (size_t p = first + 2; p < last; ++p)
		{
			const char ch = text[p];

			if (ch < '0' || ch > '9')
				return false;

			any_digit = true;
			const int32_t next = pct * 10 + (ch - '0');

			if (next < pct)
				return false;

			pct = next;
		}

		if (!any_digit)
			return false;

		if (pct < 10)
			pct = 10;
		else if (pct > 100)
			pct = 100;

		const int32_t fill_frame = pct / 10 - 1;

#ifdef USE_NX
		auto load_bar_frame = [](int32_t frame) -> Texture {
			nl::node node = nl::nx::UI.resolve(
				std::string("Login.img/Notice/Loading/bar/") + std::to_string(frame));

			if (node && node.data_type() != nl::node::type::bitmap)
			{
				if (nl::node frame0 = node["0"])
					node = frame0;
			}

			return Texture(node);
		};

		const Texture underlay = load_bar_frame(10);
		const Texture fill = load_bar_frame(fill_frame);
		// 行宽取分段帧；底轨同尺寸（109×8），缺失时退化为单层。
		const Texture& primary = fill ? fill : underlay;
		set_pending_icon(primary, underlay, first, last, skip, out_w);
		return true;
#else
		(void)text;
		(void)first;
		(void)last;
		(void)skip;
		(void)fill_frame;
		return false;
#endif
	}

	void GraphicsGL::drawtext(const DrawArgument& args, const Range<int16_t>& vertical, const std::string& text, const Text::Layout& layout, Text::Font id, Color::Name colorid, Text::Background background, int face)
	{
		// 2026-12-13 双face: 按实例选字体数组(布局期createlayout已用同一face)。
		Font* font_array = (face == 1 && has_alt_font) ? fonts_alt : fonts;
		if (locked)
			return;

		const Color& color = args.get_color();

		if (text.empty() || color.invisible())
			return;

		GLshort x = args.getpos().x();
		GLshort y = args.getpos().y();
		GLshort w = layout.width();
		GLshort h = layout.height();
		GLshort minheight = vertical.first() > 0 ? vertical.first() : SCREEN.top();
		GLshort maxheight = vertical.second() > 0 ? vertical.second() : SCREEN.bottom();

		switch (background)
		{
			case Text::Background::NAMETAG:
			{
				// If ever changing code in here confirm placements with map 10000
				for (const Text::Layout::Line& line : layout)
				{
					GLshort left = x + line.position.x() - 1;
					GLshort right = left + w + 3;
					// 盒顶贴「这一行最高的墨」：line.position.y() 就是基线，减 bitmap_top
					// 即墨迹顶。原来写死的 +6 等于假定 bt = linespace-6 = 11（PIL 口径），
					// SimHei 实测 CJK bt 只有 9/10 ⇒ 盒比字高出 2~5px。逐行取本行最大 bt，
					// 中文名（如「新」= 10）不会被裁，纯英文名也不会白留一截。
					GLshort maxbt = font_array[id].bt_short;

					for (const Text::Layout::Word& word : line.words)
					{
						Font& word_font = font_array[word.font];

						for (size_t pos = word.first; pos < word.last; )
						{
							size_t consumed = 1;
							const uint32_t cp = utf8_next(text.c_str(), pos, word.last, consumed);

							pos += consumed;

							if (cp == 0)
								continue;

							const GLshort bt = glyph_bt(word_font, cp);

							if (bt > maxbt)
								maxbt = bt;
						}
					}

					// 2026-11-28：名牌框垂直居中修复。旧 bottom = top + h - 2 用
					// layout.height()=linespace（A13 实测 19px），而 CJK 墨迹高只有
					// 13px（bt=11,rows=13，freetype 实测 simhei 13px）→ 框比字高 6px，
					// 多出的空间全堆在框底，视觉上字「贴顶、下方留白」= 用户报的偏上。
					// 改为按本行墨迹高度对称展开：top=基线-maxbt，bottom=基线+descent，
					// 上下各留 1px。maxbt 上方已由循环算出，下方墨迹 = rows - maxbt。
					GLshort top = y + line.position.y() - maxbt;
					GLshort bottom = top + h - 2;
					{
						// 墨迹高 = max(bitmap_top) + max(rows - bitmap_top)，逐字形取各自
						// 的上下延伸，不能用「最高 bt + 最高 rows」重复计 bt。
						// simhei 13px 实测：CJK bt=11,rows=13 → 上伸 11、下伸 2，墨迹高 13；
						// linespace 因 Font.height=14(ASCII) 被算成 19 → 旧框底多留 6px。
						GLshort maxdescent = 0;
						for (const Text::Layout::Word& word : line.words)
						{
							Font& word_font = font_array[word.font];
							for (size_t pos = word.first; pos < word.last; )
							{
								size_t consumed = 1;
								const uint32_t cp = utf8_next(text.c_str(), pos, word.last, consumed);
								pos += consumed;
								Font::Char* cp_char = nullptr;
								if (cp < 128) cp_char = &word_font.chars[cp];
								else { auto it = word_font.wide.find(cp); if (it != word_font.wide.end()) cp_char = &it->second; }
								if (cp_char)
								{
									GLshort desc = static_cast<GLshort>(cp_char->bh - cp_char->bt);
									if (desc > maxdescent) maxdescent = desc;
								}
							}
						}
						GLshort ink_h = maxbt + maxdescent;
						// 上下各留 1px；缺字形兜底时 ink_h 退化为 bt_short+2，仍比 linespace 小。
						if (ink_h <= 0) ink_h = font_array[id].bt_short + 2;
						bottom = top + ink_h + 2;
					}
					Color ntcolor = Color(0.0f, 0.0f, 0.0f, 0.6f);

					quads.emplace_back(left, right, top, bottom, nulloffset, ntcolor, 0.0f);
					quads.emplace_back(left - 1, left, top + 1, bottom - 1, nulloffset, ntcolor, 0.0f);
					quads.emplace_back(right, right + 1, top + 1, bottom - 1, nulloffset, ntcolor, 0.0f);
				}

				break;
			}
		}

		for (const Text::Layout::Line& line : layout)
		{
			Point<int16_t> position = line.position;

			for (const Text::Layout::Word& word : line.words)
			{
				GLshort ax = position.x() + layout.advance(word.first);
				GLshort ay = position.y();

				const GLfloat* wordcolor;

				if (word.color < Color::Name::NUM_COLORS)
					wordcolor = Color::colors[word.color];
				else
					wordcolor = Color::colors[colorid];

				Color abscolor = color * Color(wordcolor[0], wordcolor[1], wordcolor[2], 1.0f);

				// 解码走 Graphics/Utf8.h 的 utf8_next —— 与 LayoutBuilder::measure 同一个函数，
				// 排版量出来的推进量和这里逐字形累加的 ax 必然一致。
				for (size_t pos = word.first; pos < word.last; )
				{
					size_t consumed = 1;
					const uint32_t cp = utf8_next(text.c_str(), pos, word.last, consumed);

					pos += consumed;

					if (cp == 0)
						continue;

					Font& word_font = font_array[word.font];
					const Font::Char* chp;

					if (cp < 128)
					{
						chp = &word_font.chars[cp];
					}
					else
					{
						// 非 ASCII 码点 → 按需 CJK 字形。（旧逻辑对 uc >= 0x80 直接 continue，
						// 导致「新手/排行不可用」等中文字符串整体渲染为空白。）
						chp = get_wide_glyph(word_font, cp);

						if (!chp)
							continue;
					}

					const Font::Char& ch = *chp;

					GLshort char_x = x + ax + ch.bl;
					GLshort char_y = y + ay - ch.bt;
					GLshort char_width = ch.bw;
					GLshort char_height = ch.bh;
					GLshort char_bottom = char_y + char_height;

					Offset offset = ch.offset;

					if (char_bottom > maxheight)
					{
						GLshort bottom_adjust = char_bottom - maxheight;

						if (bottom_adjust < 10)
						{
							offset.bottom -= bottom_adjust;
							char_bottom -= bottom_adjust;
						}
						else
						{
							continue;
						}
					}

					if (char_y < minheight)
						continue;

					if (ax == 0 && cp == ' ')
						continue;

					ax += ch.ax;

					if (char_width <= 0 || char_height <= 0)
						continue;

					quads.emplace_back(char_x, char_x + char_width, char_y, char_bottom, offset, abscolor, 0.0f);
				}
			}
		}

	}

	void GraphicsGL::drawrectangle(int16_t x, int16_t y, int16_t width, int16_t height, float red, float green, float blue, float alpha)
	{
		if (locked)
			return;

		quads.emplace_back(x, x + width, y, y + height, nulloffset, Color(red, green, blue, alpha), 0.0f);
	}

	void GraphicsGL::drawrectangle_add(int16_t x, int16_t y, int16_t width, int16_t height, float red, float green, float blue, float alpha)
	{
		if (locked)
			return;

		quads_add.emplace_back(x, x + width, y, y + height, nulloffset, Color(red, green, blue, alpha), 0.0f);
	}

	void GraphicsGL::drawscreenfill(float red, float green, float blue, float alpha)
	{
		drawrectangle(0, 0, VWIDTH, VHEIGHT, red, green, blue, alpha);
	}
	void GraphicsGL::drawrectangle_mul(int16_t x, int16_t y, int16_t width, int16_t height, float red, float green, float blue)
	{
		if (locked)
			return;
		// alpha=1：乘色强度由 rgb 决定（越暗压得越黑），不再叠加 alpha。
		quads_mul.emplace_back(x, x + width, y, y + height, nulloffset, Color(red, green, blue, 1.0f), 0.0f);
	}

	void GraphicsGL::drawscreenmultiply(float red, float green, float blue, float amount)
	{
		if (locked || amount <= 0.0f)
			return;
		if (amount > 1.0f) amount = 1.0f;
		// 乘色系数 = lerp(1, tint, amount)，amount 平滑过渡无跳变；不再用半透明灰蒙版洗白画面。
		const float mr = 1.0f + (red - 1.0f) * amount;
		const float mg = 1.0f + (green - 1.0f) * amount;
		const float mb = 1.0f + (blue - 1.0f) * amount;
		drawrectangle_mul(0, 0, VWIDTH, VHEIGHT, mr, mg, mb);
	}

	void GraphicsGL::push_tint(const Color& color)
	{
		tint_stack.push_back(color);
	}

	void GraphicsGL::pop_tint()
	{
		if (!tint_stack.empty())
			tint_stack.pop_back();
	}

	// 当前场景 tint（栈顶所有 tint 相乘，alpha 恒 1 不改透明度）。
	static Color combined_tint(const std::vector<Color>& stack)
	{
		Color c(1.0f, 1.0f, 1.0f, 1.0f);
		for (const Color& t : stack)
			c = c * t;
		return c;
	}

	void GraphicsGL::draw_glow(int16_t x, int16_t y, int16_t radius,
		float red, float green, float blue, float intensity, bool soft)
	{
		if (locked || radius <= 0 || intensity <= 0.0f)
			return;
		if (x + radius < 0 || x - radius > VWIDTH || y + radius < 0 || y - radius > VHEIGHT)
			return;
		// texcoord 用 1..GLOW_TEX_SIZE（避开 y==0 的纯色分支），覆盖整张渐变纹理。
		const Offset off(0, 1, GLOW_TEX_SIZE, GLOW_TEX_SIZE - 1);
		Quad q(
			static_cast<GLshort>(x - radius), static_cast<GLshort>(x + radius),
			static_cast<GLshort>(y - radius), static_cast<GLshort>(y + radius),
			off, Color(red, green, blue, intensity), 0.0f);
		// 2026-12-01 层级修复：soft=true 的长尾柔光目前仅路灯使用（月光为默认
		// soft=false），属背景装饰，须画在角色之前。单独入背景批次，在
		// draw_batches 主 quads 之前加色提交；其它光晕批次与调用方不受影响。
		if (soft)
			glow_quads_soft_bg.emplace_back(std::move(q));
		else
			glow_quads.emplace_back(std::move(q));
	}


	void GraphicsGL::lock()
	{
		locked = true;
	}

	void GraphicsGL::unlock()
	{
		locked = false;
	}

	bool GraphicsGL::is_locked() const
	{
		return locked;
	}

	void GraphicsGL::draw_batches()
	{
		// 径向光晕批次绘制器：独立渐变纹理 + 加色混合，边缘由纹理 alpha 平滑到 0。
		// 临时把 shader 的 atlassize 指向渐变纹理尺寸、fontregion=0，使其统一走
		// texture2D(rgba)*colormod 分支；绘制完恢复 atlas/atlassize/fontregion。
		// 2026-12-01 从函数末段前移：使路灯柔光背景批次可在主 quads（角色）之前提交。
		auto flush_glow = [&](std::vector<Quad>& batch, GLuint tex)
		{
			if (batch.empty() || tex == 0)
				return;
			const GLsizeiptr gsize = batch.size() * sizeof(Quad);
			const GLsizeiptr gfsize = batch.size() * Quad::LENGTH;

			glBindTexture(GL_TEXTURE_2D, tex);
			glUniform2f(uniform_atlassize, GLOW_TEX_SIZE, GLOW_TEX_SIZE);
			glUniform1i(uniform_fontregion, 0);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			glEnableVertexAttribArray(attribute_coord);
			glEnableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, VBO);
			glBufferData(GL_ARRAY_BUFFER, gsize, batch.data(), GL_STREAM_DRAW);
#ifdef USE_OPENGL_ES
			{
				const size_t icount = batch.size() * 6;
				std::vector<GLushort> indices(icount);
				for (size_t i = 0; i < batch.size(); ++i)
				{
					GLushort b = static_cast<GLushort>(i * 4);
					indices[i * 6 + 0] = b;
					indices[i * 6 + 1] = b + 1;
					indices[i * 6 + 2] = b + 2;
					indices[i * 6 + 3] = b;
					indices[i * 6 + 4] = b + 2;
					indices[i * 6 + 5] = b + 3;
				}
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLushort), indices.data(), GL_STREAM_DRAW);
				glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(icount), GL_UNSIGNED_SHORT, 0);
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
			}
#else
			glDrawArrays(GL_QUADS, 0, gfsize);
#endif
			glDisableVertexAttribArray(attribute_coord);
			glDisableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			// 恢复主 atlas 的 uniform 状态，供下一帧/其它绘制使用。
			glBindTexture(GL_TEXTURE_2D, atlas);
			glUniform2f(uniform_atlassize, ATLASW, ATLASH);
			glUniform1i(uniform_fontregion, fontymax);
			batch.clear();
		};

		// 2026-12-01 层级修复：路灯柔光是背景装饰，须在角色之前绘制。
		// 在主 quads（含 tiles/objs/角色/FX）提交之前先画路灯背景柔光，
		// 之后角色 sprite 画在其上，光晕不再遮挡角色。月光等其它光晕批次
		// 仍在函数末段绘制，时机与语义不变。
		flush_glow(glow_quads_soft_bg, glow_soft_id);

		GLsizeiptr csize = quads.size() * sizeof(Quad);
		GLsizeiptr fsize = quads.size() * Quad::LENGTH;

		glEnableVertexAttribArray(attribute_coord);
		glEnableVertexAttribArray(attribute_color);
		glBindBuffer(GL_ARRAY_BUFFER, VBO);
		glBufferData(GL_ARRAY_BUFFER, csize, quads.data(), GL_STREAM_DRAW);

#ifdef USE_OPENGL_ES
		// GLES has no GL_QUADS: draw the same 4 vertices per quad as two
		// triangles via a reused index buffer (0,1,2, 0,2,3).
		{
			const size_t icount = quads.size() * 6;
			std::vector<GLushort> indices(icount);
			for (size_t i = 0; i < quads.size(); ++i)
			{
				GLushort b = static_cast<GLushort>(i * 4);
				indices[i * 6 + 0] = b;
				indices[i * 6 + 1] = b + 1;
				indices[i * 6 + 2] = b + 2;
				indices[i * 6 + 3] = b;
				indices[i * 6 + 4] = b + 2;
				indices[i * 6 + 5] = b + 3;
			}
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLushort), indices.data(), GL_STREAM_DRAW);
			glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(icount), GL_UNSIGNED_SHORT, 0);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
		}
#else
		glDrawArrays(GL_QUADS, 0, fsize);
#endif

		glDisableVertexAttribArray(attribute_coord);
		glDisableVertexAttribArray(attribute_color);
		glBindBuffer(GL_ARRAY_BUFFER, 0);

		// 乘色批次（夜色 multiply）：主批次之后、加色之前单独一次 draw。
		// 混合 GL_DST_COLOR/GL_ZERO => 结果 = dst * src.rgb，逐像素压暗而非盖灰蒙版。
		if (!quads_mul.empty())
		{
			const GLsizeiptr msize = quads_mul.size() * sizeof(Quad);
			const GLsizeiptr mfsize = quads_mul.size() * Quad::LENGTH;
			glBlendFunc(GL_DST_COLOR, GL_ZERO);
			glEnableVertexAttribArray(attribute_coord);
			glEnableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, VBO);
			glBufferData(GL_ARRAY_BUFFER, msize, quads_mul.data(), GL_STREAM_DRAW);
#ifdef USE_OPENGL_ES
			{
				const size_t icount = quads_mul.size() * 6;
				std::vector<GLushort> indices(icount);
				for (size_t i = 0; i < quads_mul.size(); ++i)
				{
					GLushort b = static_cast<GLushort>(i * 4);
					indices[i*6+0]=b; indices[i*6+1]=b+1; indices[i*6+2]=b+2;
					indices[i*6+3]=b; indices[i*6+4]=b+2; indices[i*6+5]=b+3;
				}
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size()*sizeof(GLushort), indices.data(), GL_STREAM_DRAW);
				glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(icount), GL_UNSIGNED_SHORT, 0);
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
			}
#else
			glDrawArrays(GL_QUADS, 0, mfsize);
#endif
			glDisableVertexAttribArray(attribute_coord);
			glDisableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			quads_mul.clear();
		}

		// 加色批次（灯光/光晕/光池）：主批次画完后单独一次 draw。
		// 混合切到 GL_SRC_ALPHA/GL_ONE（dst + src*alpha），画完立即还原，
		// 既有 quad 的 alpha 混合语义不受影响。
		if (!quads_add.empty())
		{
			const GLsizeiptr asize = quads_add.size() * sizeof(Quad);
			const GLsizeiptr afsize = quads_add.size() * Quad::LENGTH;

			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			glEnableVertexAttribArray(attribute_coord);
			glEnableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, VBO);
			glBufferData(GL_ARRAY_BUFFER, asize, quads_add.data(), GL_STREAM_DRAW);
#ifdef USE_OPENGL_ES
			{
				const size_t icount = quads_add.size() * 6;
				std::vector<GLushort> indices(icount);
				for (size_t i = 0; i < quads_add.size(); ++i)
				{
					GLushort b = static_cast<GLushort>(i * 4);
					indices[i * 6 + 0] = b;
					indices[i * 6 + 1] = b + 1;
					indices[i * 6 + 2] = b + 2;
					indices[i * 6 + 3] = b;
					indices[i * 6 + 4] = b + 2;
					indices[i * 6 + 5] = b + 3;
				}
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
				glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLushort), indices.data(), GL_STREAM_DRAW);
				glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(icount), GL_UNSIGNED_SHORT, 0);
				glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
			}
#else
			glDrawArrays(GL_QUADS, 0, afsize);
#endif
			glDisableVertexAttribArray(attribute_coord);
			glDisableVertexAttribArray(attribute_color);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			quads_add.clear();
		}

		// 2026-12-01 层级修复：路灯柔光背景批次已在 draw_batches 开头（主 quads 之前）
		// 经 flush_glow 提交；此处仅绘制月光等普通光晕，绘制时机与语义不变。
		flush_glow(glow_quads, glow_texture_id);   // 月光等 smoothstep（原时机，零回归）
	}

	void GraphicsGL::flush_scene()
	{
		// 一帧唯一一次清屏放在这里（Stage::draw 末尾、UI 之前）：先清黑底，
		// 再把场景主批次 + 夜色乘色 + 灯光/光晕即时提交。这样夜色只乘场景，
		// 之后 UI::draw 入队的 quad 在帧末 flush() 中绘制，不再被压暗。
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		draw_batches();
		// 主批次已提交并复制进 VBO，清空以便 UI 从空队列开始。
		if (!locked)
			quads.clear();
		scene_flushed_ = true;
	}

	// 2026-12-07: 过图触发地图名过场动画。
	void GraphicsGL::play_map_name(int32_t mapid)
	{
		mapnametransition.play(mapid);
	}

	// 2026-12-07: 每帧推进地图名过场动画。
	void GraphicsGL::update_map_name()
	{
		mapnametransition.update();
	}

	void GraphicsGL::flush(float opacity)
	{
		if (!scene_flushed_)
		{
			// 无 Stage 场景的帧（登录/过场）：本帧还没有清屏，这里兜底。
			glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT);
		}

		// fade 黑幕覆盖整帧（作用于已提交到 framebuffer 的场景 + 本批 UI）。
		const bool coverscene = opacity != 1.0f;
		if (coverscene)
		{
			const float complement = 1.0f - opacity;
			const Color color = Color(0.0f, 0.0f, 0.0f, complement);
			quads.emplace_back(SCREEN.left(), SCREEN.right(), SCREEN.top(), SCREEN.bottom(), nulloffset, color, 0.0f);
		}

		// 2026-12-07: 地图名过场已全局关闭（play_map_name注释），不再往批次插入quad。
		draw_batches();

		if (coverscene)
			quads.pop_back();
		scene_flushed_ = false;   // 下一帧复位
	}

	void GraphicsGL::read_pixels(int16_t width, int16_t height, uint8_t* out) const
	{
		// 视图宽度未必是 4 的倍数，关掉按行对齐否则回读会错位。
		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out);
		glPixelStorei(GL_PACK_ALIGNMENT, 4);
	}

	void GraphicsGL::clearscene()
	{
		if (atlas_clear_pending)
		{
			atlas_clear_pending = false;
			border = Point<GLshort>(0, fontymax);
			yrange = Range<GLshort>();
			offsets.clear();
			leftovers.clear();
			rlid = 1;
			wasted = 0;
		}

		if (!locked)
			quads.clear();
	}

	void GraphicsGL::ensure_raw(size_t id, int16_t width, int16_t height, const uint8_t* bgra)
	{
		if (!bgra || width <= 0 || height <= 0)
			return;

		if (offsets.find(id) != offsets.end())
			return;

		GLshort x = 0;
		GLshort y = 0;
		Leftover value = Leftover(0, 0, width, height);

		size_t lid = leftovers.findnode(
			value,
			[](const Leftover& val, const Leftover& leaf)
			{
				return val.width() <= leaf.width() && val.height() <= leaf.height();
			}
		);

		if (lid > 0)
		{
			const Leftover& leftover = leftovers[lid];

			x = leftover.left;
			y = leftover.top;

			GLshort width_delta = leftover.width() - width;
			GLshort height_delta = leftover.height() - height;

			leftovers.erase(lid);
			wasted -= width * height;

			if (width_delta >= MINLOSIZE && height_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x + width, y + height, width_delta, height_delta));
				rlid++;

				if (width >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x, y + height, width, height_delta));
					rlid++;
				}

				if (height >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x + width, y, width_delta, height));
					rlid++;
				}
			}
			else if (width_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x + width, y, width_delta, height + height_delta));
				rlid++;
			}
			else if (height_delta >= MINLOSIZE)
			{
				leftovers.add(rlid, Leftover(x, y + height, width + width_delta, height_delta));
				rlid++;
			}
		}
		else
		{
			if (border.x() + width > ATLASW)
			{
				border.set_x(0);
				border.shift_y(yrange.second());

				if (border.y() + height > ATLASH)
				{
					clearinternal();

					// 帧内无法立刻回收：本图本帧跳过，下一帧 clearscene 后重传。
					if (atlas_clear_pending)
						return;
				}
				else
					yrange = Range<GLshort>();
			}

			x = border.x();
			y = border.y();
			border.shift_x(width);

			if (height > yrange.second())
			{
				if (x >= MINLOSIZE && height - yrange.second() >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(0, yrange.first(), x, height - yrange.second()));
					rlid++;
				}

				wasted += x * (height - yrange.second());
				yrange = Range<int16_t>(y + height, height);
			}
			else if (height < yrange.first() - y)
			{
				if (width >= MINLOSIZE && yrange.first() - y - height >= MINLOSIZE)
				{
					leftovers.add(rlid, Leftover(x, y + height, width, yrange.first() - y - height));
					rlid++;
				}

				wasted += width * (yrange.first() - y - height);
			}
		}

#ifdef USE_OPENGL_ES
		{
			std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
			for (size_t p = 0; p < rgba.size(); p += 4)
			{
				rgba[p + 0] = bgra[p + 2];
				rgba[p + 1] = bgra[p + 1];
				rgba[p + 2] = bgra[p + 0];
				rgba[p + 3] = bgra[p + 3];
			}
			glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
		}
#else
		glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_BGRA, GL_UNSIGNED_BYTE, bgra);
#endif

		offsets.emplace(id, Offset(x, y, width, height));
	}

	void GraphicsGL::draw_raw_ex(size_t id, const Rectangle<int16_t>& rect, const Range<int16_t>& vertical,
		const Range<int16_t>& horizontal, const Color& color, float angle)
	{
		if (locked || color.invisible() || !rect.overlaps(SCREEN))
			return;
		auto it = offsets.find(id);
		if (it == offsets.end())
			return;
		Offset offset = it->second;
		offset.top += vertical.first();
		offset.bottom -= vertical.second();
		offset.left += horizontal.first();
		offset.right -= horizontal.second();
		const Color tinted = tint_stack.empty() ? color : color * combined_tint(tint_stack);
		quads.emplace_back(
			rect.left() + horizontal.first(),
			rect.right() - horizontal.second(),
			rect.top() + vertical.first(),
			rect.bottom() - vertical.second(),
			offset, tinted, angle
		);
	}

	void GraphicsGL::draw_raw(size_t id, int16_t x, int16_t y, int16_t width, int16_t height, float alpha)
	{
		if (locked || alpha <= 0.0f)
			return;

		auto it = offsets.find(id);

		if (it == offsets.end())
			return;

		Rectangle<int16_t> rect(x, x + width, y, y + height);

		if (!rect.overlaps(SCREEN))
			return;

		Color color(1.0f, 1.0f, 1.0f, alpha);
		quads.emplace_back(rect.left(), rect.right(), rect.top(), rect.bottom(), it->second, color, 0.0f);
	}
}