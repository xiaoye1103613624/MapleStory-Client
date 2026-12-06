
//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//////////////////////////////////////////////////////////////////////////////////
#include "ItemTooltip.h"

#include "../../Constants.h"

#include "../../Data/ItemData.h"

#include "../../Util/Locale.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 2026-11-16 ͼ2 �����ض��꣨frame 290x116����
		// ͼ���� 68x68 ǳ��(194,194,206) @ ����(10,32)��ͼ�� 2x �޷� 64 ���С�
		constexpr int16_t ICON_BOX_SIZE = 68;
		constexpr int16_t ICON_MAX = 64;
		constexpr float ICON_BOX_SCALE = 2.0f;
		constexpr GLfloat ICON_BOX_R = 194.0f / 255.0f;
		constexpr GLfloat ICON_BOX_G = 194.0f / 255.0f;
		constexpr GLfloat ICON_BOX_B = 206.0f / 255.0f;
		constexpr int16_t NAME_X = 8;
		// 2026-11-28: 名称上移，长名称不再与图标框/正文重叠。
		// 2026-11-29: 顶部让位给 ID 标签（y=2），名称下移到 y=18。
		constexpr int16_t NAME_Y = 18;
		constexpr int16_t QUAL_Y = 34;
		constexpr int16_t ID_Y = 2;
		constexpr int16_t BOX_X = 4;
		// 2026-11-29: 图标框下移（26→40），避免与下移后的名称区重叠。
		constexpr int16_t BOX_Y = 40;
		constexpr int16_t DESC_DX = 82;
		constexpr int16_t DESC_DY = 3;
		constexpr int16_t FRAME_W = 262;
		// ����ê�㣺����� pos+(-6) ��� fillwidth+28������ = FRAME_W/2+8��
		// 2026-11-28: 名称锚点从整框中心(139)改到正文区中心(168)，避免长名称左缘压进图标框(4..72)。
		// 与 EquipTooltip BODY_CENTER_X 同源思路。
		constexpr int16_t NAME_CENTER_X = 168;
	}

	ItemTooltip::ItemTooltip()
	{
		itemid = 0;
		iconbase_box = ColorBox(ICON_BOX_SIZE, ICON_BOX_SIZE,
			Color(ICON_BOX_R, ICON_BOX_G, ICON_BOX_B, 1.0f), 1.0f);
	}

	bool ItemTooltip::set_item(int32_t iid)
	{
		if (itemid == iid)
			return false;

		itemid = iid;

		if (itemid == 0)
			return false;

		const ItemData& idata = ItemData::get(itemid);

		itemicon = ItemData::get_display_icon(idata.get_id());
		untradable = idata.is_untradable();
		unique = idata.is_unique();

		std::string quality = "";

		if (unique && untradable)
			quality = Locale::text("equip.trade.both");
		else if (unique)
			quality = Locale::text("equip.trade.unique");
		else if (untradable)
			quality = Locale::text("equip.trade.untradable");

		// ���ƾ��У��û� 2026-11-16 ָ�������������֣�ͼ2 ʵ�⣩��
		// 2026-11-28: 名称宽度限制为正文区宽(FRAME_W-DESC_DX=180)，配合 NAME_CENTER_X=168
		// 使长名称左缘≈78（图标框右缘72 之外）、右缘≈258（框内262 之内），不与图标重叠也不出框。
		name = Text(Text::Font::A14B, Text::Alignment::CENTER, Color::Name::WHITE, idata.get_name(), FRAME_W - DESC_DX);
		// 2026-11-29 修复（描述超框/不换行）：
		// WZ 描述的换行是字面量 "\r\n"（反斜杠 r n），且可能带 #c..# 颜色标记。
		// formatted 布局对字面量 \r\n 不认得 → 整段不换行、横向溢出右框。
		// 这里把字面量 "\\r\\n" 转成真换行 '\n'，并剥掉 #c/#C 颜色标记（保留文字），
		// 再交给 Text 按正文区满宽换行。
		{
			std::string raw = idata.get_desc();
			std::string clean;
			clean.reserve(raw.size());
			for (size_t i = 0; i < raw.size(); ++i) {
				// 字面量 \r\n / \n（WZ 串里是两个字符 '\' 'r'）
				if (raw[i] == '\\' && i + 1 < raw.size() && (raw[i+1] == 'r' || raw[i+1] == 'n')) {
					if (raw[i+1] == 'r' && i + 3 < raw.size() && raw[i+2] == '\\' && raw[i+3] == 'n') i += 3; // \r\n
					else i += 1; // \n
					clean.push_back('\n');
					continue;
				}
				// 剥 #c/#C/#s 等颜色标记（保留标记内文字）
				if (raw[i] == '#' && i + 1 < raw.size() && (raw[i+1]=='c'||raw[i+1]=='C'||raw[i+1]=='s')) { i += 1; continue; }
				if (raw[i] == '#') continue; // 闭合 #
				clean.push_back(raw[i]);
			}
			// 正文区满宽 180（原 172 右侧留白过多导致换行偏早但单行仍溢出）
			desc = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE, clean, FRAME_W - DESC_DX);
		}
		qual = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::ORANGE, quality, FRAME_W);
		// 2026-11-29: ID 标签（名称上方显示真实 id）
		itemid_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
		                    "ID: " + std::to_string(iid));

		fillwidth = FRAME_W;
		// 2026-11-29 修复（空 desc 道具 tooltip 只剩一截）：
		// 上一版纯内容自适应对 desc 为空的道具（如 5064501/5064502 涅槃火焰，
		// String/Cash.img 无 desc 节点）算出极小 fillheight → backdrop 塌缩成一条。
		// 加入最小高度 = 图标框(68) + BOX_Y(26) + 底部留白(14) = 108，保证空描述也有完整框。
		{
			const int16_t name_area = NAME_Y + name.height() + 4;
			const int16_t body_area = BOX_Y + DESC_DY + desc.height() + 14;
			const int16_t MIN_H = BOX_Y + ICON_BOX_SIZE + 14;  // 108
			int16_t h = name_area > body_area ? name_area : body_area;
			fillheight = h > MIN_H ? h : MIN_H;
		}
		descdelta = 0;

		return true;
	}

	void ItemTooltip::draw_item_icon(Point<int16_t> pos) const
	{
		iconbase_box.draw(pos);

		// 2026-12-06: 现金道具右下角标。
		const ItemData& tip_idata = ItemData::get(itemid);
		if (tip_idata && tip_idata.is_cashitem())
		{
			static const Texture cashmark = nl::nx::UI["CashShop.img"]["CashItem"]["0"];
			if (cashmark.is_valid())
				cashmark.draw(pos + Point<int16_t>(ICON_BOX_SIZE, ICON_BOX_SIZE));
		}

		if (!itemicon.is_valid())
			return;

		float s = ICON_BOX_SCALE;
		{
			float sx = static_cast<float>(ICON_MAX) / static_cast<float>(itemicon.width());
			float sy = static_cast<float>(ICON_MAX) / static_cast<float>(itemicon.height());
			float m = sx < sy ? sx : sy;
			float fit = m < 1.0f ? m : 1.0f;
			s = s * fit;
		}

		const Point<int16_t> ivorg = itemicon.get_origin();
		const int16_t hw = static_cast<int16_t>(itemicon.width() * s) / 2;
		const int16_t hh = static_cast<int16_t>(itemicon.height() * s) / 2;
		const Point<int16_t> iconpos(
			pos.x() + ICON_BOX_SIZE / 2 + static_cast<int16_t>(ivorg.x() * s) - hw,
			pos.y() + ICON_BOX_SIZE / 2 + static_cast<int16_t>(ivorg.y() * s) - hh
		);

		itemicon.draw(DrawArgument(iconpos, s, s));

	}

	void ItemTooltip::draw(Point<int16_t> pos) const
	{
		if (itemid == 0)
			return;

		int16_t max_width = Constants::Constants::get().get_viewwidth();
		int16_t max_height = Constants::Constants::get().get_viewheight();
		int16_t cur_width = pos.x() + fillwidth + 32;
		int16_t cur_height = pos.y() + fillheight + 40;

		int16_t adj_x = cur_width - max_width;
		int16_t adj_y = cur_height - max_height;

		// 2026-11-26 修复：descdelta 已在 set_item 里计入 fillheight(:84)，
		// 这里再作为 adj_d 加一次会让 desc>80 时底部多出一个 descdelta 的空白。改为 0。
		int16_t adj_d = 0;
		int16_t adj_t = (untradable || unique) ? 19 : 0;

		if (adj_x > 0)
			pos.shift_x(adj_x * -1);

		if (adj_y > 0)
			pos.shift_y(adj_y * -1);

		// �û� m01377 �ڣ���ʮ��֯�ƣ���װ�� tooltip ���ȱ���ھ�
		backdrop.draw(pos + Point<int16_t>(-6, -6), fillwidth + 28, fillheight + adj_t + adj_d + 18, false);
		// 2026-11-29: 名称上方显示 "ID: 真实id"
		itemid_label.draw(pos + Point<int16_t>(BOX_X + DESC_DX, ID_Y));
		name.draw(pos + Point<int16_t>(NAME_CENTER_X, NAME_Y));

		if (untradable || unique)
			qual.draw(pos + Point<int16_t>(NAME_CENTER_X, QUAL_Y));

		pos.shift(BOX_X, BOX_Y + adj_t);

		draw_item_icon(pos);
		desc.draw(pos + Point<int16_t>(DESC_DX, DESC_DY));
	}
}
