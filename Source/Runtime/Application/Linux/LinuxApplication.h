#pragma once

#include "Application/Application.h"

#if PLATFORM_LINUX

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

struct xcb_generic_event_t;
struct xcb_key_press_event_t;
struct xcb_button_press_event_t;
struct xcb_motion_notify_event_t;
struct xcb_configure_notify_event_t;
struct xcb_client_message_event_t;
struct xcb_connection_t;

class LinuxWindow;

/// The X11 implementation of Application.
///
/// XCB delivers events per connection, and every window owns its own connection, so the message
/// pump walks the windows that are still alive instead of a single global queue like Win32 does.
class LinuxApplication : public Application
{
public:
	LinuxApplication();
	virtual ~LinuxApplication();

	virtual void PumpMessages() override final;

	virtual std::shared_ptr<Window> MakeWindow(uint32_t Width, uint32_t Height, EWindowMode WindowMode, const char* Title) override final;

protected:
	virtual EKeyboardKey DecodeKeyboardKey(uint64_t KeyCode, int64_t Mask, KeyModifiers& Modifiers) override final;

private:
	/// The keyboard mapping of one connection. XCB reports keycodes, everything above this layer
	/// wants keysyms, and the table that translates between them is fetched once per connection.
	struct FKeyMap
	{
		xcb_connection_t* Connection = nullptr;

		/// Server side first keycode. The table is indexed by (keycode - FirstKeyCode).
		uint8_t FirstKeyCode = 0u;

		/// Keysyms every keycode carries, one per modifier level.
		uint8_t KeysymsPerKeyCode = 1u;

		std::vector<uint32_t> Keysyms;

		/// Column 0 is unshifted, column 1 shifted.
		uint32_t GetKeysym(uint8_t KeyCode, bool bShifted) const;
	};

	const FKeyMap* GetKeyMap(xcb_connection_t* Connection);

	void PumpWindow(LinuxWindow& Window);

	void HandleEvent(LinuxWindow& Window, const xcb_generic_event_t& Event);

	void HandleKey(LinuxWindow& Window, const xcb_key_press_event_t& Event, bool bPressed);
	void HandleButton(LinuxWindow& Window, const xcb_button_press_event_t& Event, bool bPressed);
	void HandleMotion(LinuxWindow& Window, const xcb_motion_notify_event_t& Event);
	void HandleConfigure(LinuxWindow& Window, const xcb_configure_notify_event_t& Event);
	void HandleClientMessage(LinuxWindow& Window, const xcb_client_message_event_t& Event);

	/// Fills Modifiers from the keys currently held down. The X11 state mask only carries "some
	/// shift", never which of the two, so the left/right split comes from tracking keycodes.
	void CollectModifiers(uint32_t State, KeyModifiers& Modifiers) const;

	/// X11 has no notion of a double click, so it is synthesized from the timing between presses.
	bool IsDoubleClick(size_t ButtonIndex, uint32_t Time, int16_t X, int16_t Y);

private:
	/// Windows seen through MakeWindow, held weakly: the caller owns them, and the pump drops an
	/// entry as soon as the last owner goes away.
	std::vector<std::weak_ptr<LinuxWindow>> m_Windows;

	FKeyMap m_KeyMap;

	/// Every keycode seen down. 256 entries because XCB keycodes are a uint8_t.
	std::array<bool, 256> m_PressedKeys{};

	/// Last press of each mouse button, for the double click above. Indexed by the EMouseButton
	/// value itself, which is Left, Right, Middle - the order only matters for being distinct.
	std::array<uint32_t, 3> m_LastClickTime{};
	std::array<int16_t, 3> m_LastClickPositionX{};
	std::array<int16_t, 3> m_LastClickPositionY{};
};

#endif // PLATFORM_LINUX
