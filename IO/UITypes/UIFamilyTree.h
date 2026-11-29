//////////////////////////////////////////////////////////////////////////////////
//	Family pedigree tree — FAMILY_CHART_RESULT (showPedigree)
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"

#include <string>
#include <vector>

namespace ms
{
	struct FamilyTreeEntry
	{
		int32_t chr_id = 0;
		int32_t senior_id = 0;
		int16_t job = 0;
		uint16_t level = 0;
		bool online = false;
		int32_t rep = 0;
		int32_t tot_rep = 0;
		std::string name;
	};

	class UIFamilyTree : public UIDragElement<PosFAMILYTREE>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::FAMILYTREE;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIFamilyTree();

		void draw(float inter) const override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		UIElement::Type get_type() const override;

		void set_chart(int32_t viewed_id, std::vector<FamilyTreeEntry> entries, int16_t add_enabled);
		// 四源深核 2026-11-24：无预名/无选中时弹原生式输入框（Angel RegisterJunior_@0x8082fe /
		// _UnregisterCharacter@0x80b7cc / SendUseFamilyPrivilege@0xa3427a 均走 CUtilDlgEx INPUT_STR）。
		void prompt_add_junior();
		void prompt_separate();
		void prompt_summon();
		// 四源深核 2026-11-24：按 senior_id 判断断绝方向派发包（IDA _UnregisterCharacter@0x80b7cc
		// + s9 FamilySeparateHandler.java:43）——断长辈=0x95空包，断晚辈=0x94带cid。
		void dispatch_separate(int32_t cid);
		int32_t get_selected_cid() const { return selected_cid; }
		const FamilyTreeEntry* selected_entry() const;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : uint16_t { BtClose, BtBye, BtLeft, BtRight, BtJunior };

		// 四源深核 2026-11-24：Angel _FindItemByPoint@0x80acd3 / dword_BE2778 的 11 槽位
		// 矩形 [x,y,x+133,y+34]。0=leader(院长)，1-4=senior长辈链，5-6=junior空位，7-10=superjunior同学。
		static constexpr int16_t SLOT_W = 133;
		static constexpr int16_t SLOT_H = 34;
		static const Point<int16_t> SLOT_POS[11];

		bool has_assets;
		int32_t viewed_id;
		int16_t add_enabled;
		int32_t selected_cid = 0;
		int16_t page_index = 0;   // BtLeft/BtRight 本地翻页（Angel OnButtonClicked 0x7D1/0x7D2，不发包）
		Texture backgrnd;
		Texture selected;
		Texture plate_leader[2];  // FamilyTree/PlateLeader 0/1（134×36）
		Texture plate_others[2];  // FamilyTree/PlateOthers 0/1（133×34）
		std::vector<FamilyTreeEntry> entries;
		std::vector<int> slot_entry;    // 11 槽各自对应的 entries 下标，-1=空槽
		Text slot_names[11];            // 每槽位名字
		Text slot_levels[11];           // 每槽位 Lv./[ON 等
		// 「学院总人数」「院长」「老师」「同学」标签已烘焙在 backgrnd；
		// header 改为学院总人数数字，画在左上白输入框 x23-104。
		Text header;
	};
}
