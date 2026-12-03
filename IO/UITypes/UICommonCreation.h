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
#pragma once

#include "../UIElement.h"

#include "../Components/Charset.h"
#include "../Components/Textfield.h"

#include "../../Template/BoolPair.h"

#include "../../Character/Look/CharLook.h"
#include "../../Graphics/Animation.h"
#include "../../Graphics/Geometry.h"

namespace ms
{
	class UICommonCreation : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::CLASSCREATION;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = false;

		UICommonCreation(const std::string& classType);
		// [192 整链] 通用创角：packetJob 为 CREATE_CHAR 的 job 字段（192 模式 = 100000 + JobType.type）。
		// -1 表示走 083 旧 className→job 映射。外观节点按 classType 读取，缺失回落 adventurer。
		UICommonCreation(const std::string& classType, int32_t packetJob);
		~UICommonCreation() override;

		void draw(float inter) const override;
		void update() override;

		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

		void send_naming_result(bool nameused);

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

		std::vector<Sprite> sprites_background;
		std::vector<Sprite> sprites_lookboard;

	private:
		void init_modern(nl::node Login, nl::node Common);
		void init_classic(nl::node Login, nl::node Common);
		// 原生 classic step4「设定角色」阶段：坐标权威为运行时 charSet 位图
		// 烘焙槽位 / 尺寸 / origin / 帧 delay（notes/native-step4-layout.md），
		// 而非 img 的 pos 向量。第四轮已推翻「显式预留」裁决。
		void randomize_look();
		void draw_classic_look_stage(float inter) const;
		void enter_classic_look_stage();
		void leave_classic_look_stage();
		void create_new_character();
		void load_char_look();
		void load_classic_char_look();
		void load_classic_gender_pool(bool female, nl::node gender_node);
		void enable_char_look();
		void disable_char_look();
		void set_classic_yes_no(uint8_t step);
		void check_names();
		/// [083还原] 依据当前发型/发色索引刷新发色行文字（MinMS Hair::getcolor）。
		void update_hair_color_name();

		const std::string& get_equipname(EquipSlot::Id slot) const;

		Point<int16_t> getGenderTopPos();
		Point<int16_t> getBoardMidPos();
		Point<int16_t> getBoardBottomPos();
		Point<int16_t> getAvatarSelPos(size_t index);
		Point<int16_t> getGenderSelectMalePos();
		Point<int16_t> getGenderSelectFemalePos();
		int16_t getCharLookY();
		Point<int16_t> getCharLookLeftPos();
		Point<int16_t> getCharLookRightPos();
		Point<int16_t> getBtYesPos(uint8_t step);
		Point<int16_t> getBtNoPos(uint8_t step);
		Point<int16_t> getHairSelectPos(size_t index);
		Color::Name getNewCharNameColor();
		Rectangle<int16_t> getNewCharNameRect();
		size_t getVerticalCount() const;
		int16_t getVerticalAdj() const;
		Point<int16_t> getNamePos(size_t index) const;
		Point<int16_t> getNameboardPos() const;
		Point<int16_t> getTextfieldPos() const;
		int16_t getMaxWidth() const;

		enum Buttons : uint16_t
		{
			BtStart,
			BtPreview,
			BtYes,
			BtNo,
			BtSkinLeft,
			BtSkinRight,
			BtFaceLeft,
			BtFaceRight,
			BtHairLeft,
			BtHairRight,
			BtTopLeft,
			BtTopRight,
			BtBottomLeft,
			BtBottomRight,
			BtCapeLeft,
			BtCapeRight,
			BtShoesLeft,
			BtShoesRight,
			BtWeaponLeft,
			BtWeaponRight,
			BtGenderMale,
			BtGenderFemale,
			BtDice,
			BtHairSelect0,
			BtHairSelect1,
			BtHairSelect2,
			BtHairSelect3,
			BtHairSelect4,
			BtHairSelect5,
			BtHairSelect6,
			BtHairSelect7,
			BtHairColorLeft,    // [083还原] 发色行左右箭头（MinMS BT_CHARC_HAIRCL/CR）
			BtHairColorRight,
			BtViewAll,
			BtCheckDuplicate,   // [重建] step4「重复检测/更新」按钮（原生 NewChar/BtCheck）——083还原后不激活
			LENGTH
		};

		std::map<std::string, std::string> class_map =
		{
			{ "000",	"adventurer"	},
			{ "1000",	"cygnusKnight"	},
			{ "2000",	"aran"			},
			{ "2001",	"evan"			},
			{ "0004",	"dualBlade"		}
		};

		// [192 整链] >=0 时覆盖 className→job 的旧映射，直接作为 CREATE_CHAR 的 job 发出。
		int32_t packetJob = -1;

		Text version;
		Point<int16_t> version_pos;

		// 原生 classic 建角页左侧栏（创建角色步骤框 / 选择的:世界信息框 / 世界名·频道文本）。
		Sprite step_create;
		Sprite selworld_box;
		Text world_text;
		Text channel_text;
		Texture nameboard;
		std::vector<Sprite> sprites_char_look;
		std::vector<Sprite> sprites_gender_select;

		Point<int16_t> avatarOrigin;
		Point<int16_t> charNameOrigin;
		Point<int16_t> genderOrigin;
		Point<int16_t> newAvatarPos;
		int16_t vCanvasCount;
		int16_t genderTopHeight;
		int16_t boardMidHeight;

		nl::node BtYesPos;
		nl::node BtNoPos;

		size_t hairSelectSize;
		Randomizer randomizer;

		bool classic_mode;
		bool female;
		bool genderSelected;
		bool charLookSelected;
		bool charNameSelected;
		bool newCharNameDisabled;
		bool choosableGender;
		std::string classType;
		std::string className;

		Point<int16_t> classic_yes_gender;
		Point<int16_t> classic_no_gender;
		Point<int16_t> classic_yes_avatar;
		Point<int16_t> classic_no_avatar;
		Point<int16_t> classic_yes_name;
		Point<int16_t> classic_no_name;
		Texture classic_gender_male;
		Texture classic_gender_female;
		Sprite classic_dice;

		// 原生 step4 外观 / 发色阶段（notes/native-step4-layout.md）：
		// charSet 米黄内容区板内 (8,100)-(211,273)，9 行 avatarSel 200x17 按 18px 步距铺满；
		// 屏幕绝对落点 (323,150) 为几何避让推导值（低置信度，已在对照表 §5 标为决策点）。
		bool classic_look_stage;
		bool classic_creation_sent;	// 外观阶段「确定」只发一次包
		Point<int16_t> classic_charset_pos;
		// [原生布局] 三职业 charSet 底板不同：冒险家/骑士团 225x377 带-content，
		// 战神 270x272 空白羊皮纸。按职业配置行距/起点/底部小板，避免统一偏置错位。
		int16_t classic_row_stride;        // 9 行 avatarSel 行距（冒险家/骑士团19，战神16）
		Point<int16_t> classic_row_origin; // 首行 avatarSel 相对 charset_pos 的偏置
		Point<int16_t> classic_name_col;   // 每行名称文字相对 charset_pos 的偏置
		Point<int16_t> classic_footer_origin; // 底部小板（骰子/BtCheck）相对 charset_pos
		Texture classic_charset;
		Texture classic_avatar_sel[9][2];	// [行][0=normal, 1=disabled(不可切换)]
		Texture classic_stat_tb;
		// [重建] step4 属性框数值（力量/敏捷/智力/运气）——statTb 位图只有标签，数值需动态绘制。
		Text classic_stat_values[4];
		Point<int16_t> classic_stat_values_pos;
		std::vector<Frame> classic_dice_frames;
		std::vector<ColorBox> classic_hair_swatches;
		size_t classic_dice_frame;
		uint16_t classic_dice_elapsed;
		bool classic_dice_playing;

		Charset createLimitNum;
		Point<int16_t> createLimitPos;

		CharLook newCharLook;
		Point<int16_t> newCharNamePos;
		Textfield newCharName;
		// 名字查重通过后 Textfield 转 DISABLED（draw 直接 return），
		// 用只读 Text 在吊牌上继续呈现已确认名字。
		Text confirmed_name;
		Point<int16_t> classic_name_shift;

		size_t faceIndex;
		Text faceName;
		BoolPair<std::vector<int64_t>> faces;

		size_t hairStyleIndex;
		Text hairStyleName;
		BoolPair<std::vector<int64_t>> hairStyles;

		bool hairColorEnabled;
		size_t hairColorIndex;
		Text hairColorName;  // [083还原] 发色行文字（MinMS haircname=get_hair()->getcolor()）
		BoolPair<std::unordered_map<int64_t, std::vector<int64_t>>> hairColors;

		size_t skinColorIndex;
		Text skinColorName;
		std::vector<int64_t> skinColors;

		size_t topIndex;
		Text topName;
		BoolPair<std::vector<int64_t>> tops;

		bool capeEnabled;
		size_t capeIndex;
		Text capeName;
		BoolPair<std::vector<int64_t>> capes;

		bool bottomEnabled;
		size_t bottomIndex;
		Text bottomName;
		BoolPair<std::vector<int64_t>> bottoms;

		size_t shoeIndex;
		Text shoeName;
		BoolPair<std::vector<int64_t>> shoes;

		size_t weaponIndex;
		Text weaponName;
		BoolPair<std::vector<int64_t>> weapons;
	};
}