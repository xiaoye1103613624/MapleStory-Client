#pragma once
#include "../UIDragElement.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"
namespace ms {
class UIArtMegaphone : public UIDragElement<PosNOTICE> {
public:
	static constexpr Type TYPE = UIElement::Type::ARTMEGAPHONE;
	static constexpr bool FOCUSED = true;
	static constexpr bool TOGGLED = false;
	UIArtMegaphone();
	void draw(float inter) const override;
	void send_key(int32_t keycode, bool pressed, bool escape) override;
	UIElement::Type get_type() const override;
	// 2026-12-01：双击 5073x(心形)/5077x(三行) 艺术喇叭 → 输入窗 → 发包。
	void begin_send(int16_t slot, int32_t itemid);
protected:
	Button::State button_pressed(uint16_t buttonid) override;
private:
	enum Buttons : uint16_t { BtEx, BtPreView };
	int16_t send_slot = 0;
	int32_t send_itemid = 0;
	bool has_assets = false;
	Texture backgrnd;
};
class UIAvatarMegaphone : public UIDragElement<PosNOTICE> {
public:
	static constexpr Type TYPE = UIElement::Type::AVATARMEGAPHONE;
	static constexpr bool FOCUSED = true;
	static constexpr bool TOGGLED = false;
	UIAvatarMegaphone();
	void draw(float inter) const override;
	void send_key(int32_t keycode, bool pressed, bool escape) override;
	UIElement::Type get_type() const override;
	void set_tip(const std::string& tip);
	// 2026-12-01：双击 539x 头像喇叭道具时进入"发送模式"，输完发 UseAvatarMegaphonePacket。
	// 接收展示窗（AvatarMegaphoneHandler set_tip）不调此方法，二者共用同一 TYPE。
	void begin_send(int16_t slot, int32_t itemid);
protected:
	Button::State button_pressed(uint16_t buttonid) override;
private:
	enum Buttons : uint16_t { BtOk, BtCancel };
	bool has_assets = false;
	Texture backgrnd;
	Text tip_label;
};
}
