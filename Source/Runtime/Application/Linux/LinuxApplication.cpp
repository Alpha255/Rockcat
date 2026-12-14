#include "Core/Definitions.h"

#if PLATFORM_LINUX

#include "Application/Linux/LinuxApplication.h"
#include "Application/Linux/LinuxWindow.h"
#include "Core/SpdLogging.h"

#include <xcb/xcb.h>

#include <cmath>
#include <cstdlib>

namespace
{
	/// X11 keysyms. The values are fixed by the protocol and are part of its ABI, so they are
	/// spelled out here instead of pulling in <X11/keysym.h> for them - the same reason the window
	/// avoids Xlib.
	static constexpr uint32_t XK_BackSpace  = 0xff08u;
	static constexpr uint32_t XK_Tab        = 0xff09u;
	static constexpr uint32_t XK_Return     = 0xff0du;
	static constexpr uint32_t XK_Escape     = 0xff1bu;
	static constexpr uint32_t XK_Home       = 0xff50u;
	static constexpr uint32_t XK_Left       = 0xff51u;
	static constexpr uint32_t XK_Up         = 0xff52u;
	static constexpr uint32_t XK_Right      = 0xff53u;
	static constexpr uint32_t XK_Down       = 0xff54u;
	static constexpr uint32_t XK_Prior      = 0xff55u;
	static constexpr uint32_t XK_Next       = 0xff56u;
	static constexpr uint32_t XK_End        = 0xff57u;
	static constexpr uint32_t XK_Insert     = 0xff63u;
	static constexpr uint32_t XK_Delete     = 0xffffu;
	static constexpr uint32_t XK_Shift_L    = 0xffe1u;
	static constexpr uint32_t XK_Shift_R    = 0xffe2u;
	static constexpr uint32_t XK_Control_L  = 0xffe3u;
	static constexpr uint32_t XK_Control_R  = 0xffe4u;
	static constexpr uint32_t XK_Caps_Lock  = 0xffe5u;
	static constexpr uint32_t XK_Meta_L     = 0xffe7u;
	static constexpr uint32_t XK_Meta_R     = 0xffe8u;
	static constexpr uint32_t XK_Alt_L      = 0xffe9u;
	static constexpr uint32_t XK_Alt_R      = 0xffeau;
	static constexpr uint32_t XK_Super_L    = 0xffebu;
	static constexpr uint32_t XK_Super_R    = 0xffecu;

	/// F1 through F12 are consecutive keysyms.
	static constexpr uint32_t XK_F1 = 0xffbeu;
	static constexpr uint32_t XK_F12 = 0xffc9u;

	/// What one notch of a wheel translates to, matching what WindowsApplication normalizes its
	/// WHEEL_DELTA to. Buttons 4 and 5 are wheel up and wheel down in the core protocol.
	static constexpr float kWheelNotch = 1.0f;

	static constexpr uint32_t kDoubleClickMilliseconds = 400u;

	/// A press that lands further than this from the previous one is a new click, not a double one.
	static constexpr int kDoubleClickSlop = 4;

	EKeyboardKey TranslateKeysym(uint32_t Keysym)
	{
		/// Printable ASCII is its own keysym, which is what EKeyboardKey::A through Z and Num0
		/// through Num9 are valued at as well - so the letters only need folding to upper case.
		if (Keysym >= ' ' && Keysym <= '~')
		{
			if (Keysym >= 'a' && Keysym <= 'z')
			{
				return static_cast<EKeyboardKey>(Keysym - 'a' + 'A');
			}
			return static_cast<EKeyboardKey>(Keysym);
		}

		if (Keysym >= XK_F1 && Keysym <= XK_F12)
		{
			return static_cast<EKeyboardKey>(
				static_cast<uint8_t>(EKeyboardKey::F1) + static_cast<uint8_t>(Keysym - XK_F1));
		}

		switch (Keysym)
		{
		case XK_Escape:     return EKeyboardKey::Esc;
		case XK_Tab:        return EKeyboardKey::Tab;
		case XK_Return:     return EKeyboardKey::Enter;
		case XK_BackSpace:  return EKeyboardKey::Backspace;
		case XK_Insert:     return EKeyboardKey::Insert;
		case XK_Delete:     return EKeyboardKey::Delete;
		case XK_Home:       return EKeyboardKey::Home;
		case XK_End:        return EKeyboardKey::End;
		case XK_Prior:      return EKeyboardKey::PageUp;
		case XK_Next:       return EKeyboardKey::PageDown;
		case XK_Left:       return EKeyboardKey::Left;
		case XK_Up:         return EKeyboardKey::Up;
		case XK_Right:      return EKeyboardKey::Right;
		case XK_Down:       return EKeyboardKey::Down;
		case XK_Shift_L:    return EKeyboardKey::LeftShift;
		case XK_Shift_R:    return EKeyboardKey::RightShift;
		case XK_Control_L:  return EKeyboardKey::LeftCtrl;
		case XK_Control_R:  return EKeyboardKey::RightCtrl;
		case XK_Alt_L:      return EKeyboardKey::LeftAlt;
		case XK_Alt_R:      return EKeyboardKey::RightAlt;
		case XK_Meta_L:     return EKeyboardKey::LeftMenu;
		case XK_Meta_R:     return EKeyboardKey::RightMenu;
		case XK_Super_L:    return EKeyboardKey::LeftMenu;
		case XK_Super_R:    return EKeyboardKey::RightMenu;
		case XK_Caps_Lock:  return EKeyboardKey::CapsLock;
		default:            return EKeyboardKey::OEM;
		}
	}
}

uint32_t LinuxApplication::FKeyMap::GetKeysym(uint8_t KeyCode, bool bShifted) const
{
	if (Keysyms.empty() || KeyCode < FirstKeyCode)
	{
		return 0u;
	}

	/// Anything past the second column is a further modifier level (AltGr and friends), which
	/// nothing above this layer has a use for.
	const size_t Column = bShifted ? 1u : 0u;
	if (Column >= KeysymsPerKeyCode)
	{
		return 0u;
	}

	const size_t Index = (static_cast<size_t>(KeyCode - FirstKeyCode) * KeysymsPerKeyCode) + Column;
	return Index < Keysyms.size() ? Keysyms[Index] : 0u;
}

LinuxApplication::LinuxApplication()
	: Application()
{
}

LinuxApplication::~LinuxApplication() = default;

const LinuxApplication::FKeyMap* LinuxApplication::GetKeyMap(xcb_connection_t* Connection)
{
	if (!Connection)
	{
		return nullptr;
	}

	if (m_KeyMap.Connection == Connection && !m_KeyMap.Keysyms.empty())
	{
		return &m_KeyMap;
	}

	const xcb_setup_t* Setup = ::xcb_get_setup(Connection);
	if (!Setup)
	{
		return nullptr;
	}

	const uint8_t Count = static_cast<uint8_t>(Setup->max_keycode - Setup->min_keycode + 1u);

	const xcb_get_keyboard_mapping_cookie_t Cookie =
		::xcb_get_keyboard_mapping(Connection, Setup->min_keycode, Count);

	xcb_generic_error_t* Error = nullptr;
	xcb_get_keyboard_mapping_reply_t* Reply = ::xcb_get_keyboard_mapping_reply(Connection, Cookie, &Error);
	::free(Error);

	if (!Reply)
	{
		return nullptr;
	}

	const xcb_keysym_t* Keysyms = ::xcb_get_keyboard_mapping_keysyms(Reply);
	const int Length = ::xcb_get_keyboard_mapping_keysyms_length(Reply);

	m_KeyMap.Connection = Connection;
	m_KeyMap.FirstKeyCode = Reply->first_keycode;
	m_KeyMap.KeysymsPerKeyCode = Reply->keysyms_per_keycode;
	m_KeyMap.Keysyms.assign(Keysyms, Keysyms + Length);

	::free(Reply);
	return &m_KeyMap;
}

std::shared_ptr<Window> LinuxApplication::MakeWindow(uint32_t Width, uint32_t Height, EWindowMode /*WindowMode*/, const char* Title)
{
	auto NewWindow = std::make_shared<LinuxWindow>(Width, Height, Title);

	/// Ownership stays with the caller: only the events of this window are of interest afterwards,
	/// and the pump drops the entry as soon as the last owner goes away.
	m_Windows.push_back(NewWindow);

	/// Fetch the mapping now rather than on the first key press, so a dead connection is noticed
	/// before anything is asked of it.
	GetKeyMap(NewWindow->GetConnection());

	return NewWindow;
}

void LinuxApplication::PumpMessages()
{
	/// Drained instead of a single event per frame, for the same reason WindowsApplication drains
	/// its queue: a key press alone is already several events (press, release, and the modifier
	/// churn around them), and handling one per frame makes input lag behind the presentation.
	for (size_t Index = 0u; Index < m_Windows.size();)
	{
		std::shared_ptr<LinuxWindow> Window = m_Windows[Index].lock();
		if (!Window)
		{
			m_Windows.erase(m_Windows.begin() + static_cast<std::ptrdiff_t>(Index));
			continue;
		}

		PumpWindow(*Window);
		++Index;
	}
}

void LinuxApplication::PumpWindow(LinuxWindow& Window)
{
	xcb_connection_t* Connection = Window.GetConnection();
	if (!Connection)
	{
		return;
	}

	GetKeyMap(Connection);

	while (xcb_generic_event_t* RawEvent = ::xcb_poll_for_event(Connection))
	{
		/// The high bit marks an event xcb synthesized itself. Those carry no payload worth reading,
		/// which is why the type is masked off before it is switched on.
		if ((RawEvent->response_type & 0x7fu) != 0u)
		{
			HandleEvent(Window, *RawEvent);
		}

		::free(RawEvent);
	}

	/// A dead connection has nothing left to deliver and never produces another event, so losing
	/// the server is the same as being asked to quit.
	if (::xcb_connection_has_error(Connection) != 0)
	{
		DispatchAppQuitMessage();
		SetStatus(EStatus::Quit);
	}
}

void LinuxApplication::HandleEvent(LinuxWindow& Window, const xcb_generic_event_t& Event)
{
	const uint8_t Type = Event.response_type & 0x7fu;

	switch (Type)
	{
	case XCB_KEY_PRESS:
		HandleKey(Window, reinterpret_cast<const xcb_key_press_event_t&>(Event), true);
		break;
	case XCB_KEY_RELEASE:
		HandleKey(Window, reinterpret_cast<const xcb_key_press_event_t&>(Event), false);
		break;
	case XCB_BUTTON_PRESS:
		HandleButton(Window, reinterpret_cast<const xcb_button_press_event_t&>(Event), true);
		break;
	case XCB_BUTTON_RELEASE:
		HandleButton(Window, reinterpret_cast<const xcb_button_press_event_t&>(Event), false);
		break;
	case XCB_MOTION_NOTIFY:
		HandleMotion(Window, reinterpret_cast<const xcb_motion_notify_event_t&>(Event));
		break;
	case XCB_CONFIGURE_NOTIFY:
		HandleConfigure(Window, reinterpret_cast<const xcb_configure_notify_event_t&>(Event));
		break;
	case XCB_CLIENT_MESSAGE:
		HandleClientMessage(Window, reinterpret_cast<const xcb_client_message_event_t&>(Event));
		break;
	case XCB_FOCUS_IN:
		DispatchAppActiveMessage();
		break;
	case XCB_FOCUS_OUT:
		DispatchAppInactiveMessage();
		break;
	case XCB_DESTROY_NOTIFY:
		DispatchAppQuitMessage();
		SetStatus(EStatus::Quit);
		break;
	case XCB_EXPOSE:
		/// Nothing to do: the frame is drawn by the renderer on its own schedule, and repainting
		/// into the window is the swap chain's job rather than this one's.
		break;
	default:
		break;
	}
}

void LinuxApplication::HandleKey(LinuxWindow& Window, const xcb_key_press_event_t& Event, bool bPressed)
{
	(void)Window;

	/// Recorded before decoding so a modifier reports itself as down on the very event that presses
	/// it, and still as down on the event that releases it.
	if (bPressed)
	{
		m_PressedKeys[Event.detail] = true;
	}

	KeyModifiers Modifiers;
	const EKeyboardKey Key = DecodeKeyboardKey(Event.detail, Event.state, Modifiers);

	if (bPressed)
	{
		DispatchKeyDownMessage(KeyEvent{ Key, Event.detail }, Modifiers);

		/// Translated for the printable ASCII subset only. Anything beyond it - dead keys,
		/// compose sequences, IME input, non Latin scripts - needs XKB or an input method, which
		/// is a separate piece of work and deliberately not guessed at here.
		const uint32_t Keysym = m_KeyMap.GetKeysym(Event.detail, (Event.state & XCB_MOD_MASK_SHIFT) != 0);
		if (Keysym >= ' ' && Keysym <= '~')
		{
			DispatchKeyCharMessage(static_cast<char>(Keysym));
		}
	}
	else
	{
		DispatchKeyUpMessage(KeyEvent{ Key, Event.detail }, Modifiers);
		m_PressedKeys[Event.detail] = false;
	}
}

void LinuxApplication::HandleButton(LinuxWindow& Window, const xcb_button_press_event_t& Event, bool bPressed)
{
	(void)Window;

	const Math::Vector2 CursorPos(static_cast<float>(Event.event_x), static_cast<float>(Event.event_y));

	switch (Event.detail)
	{
	case XCB_BUTTON_INDEX_1:
	case XCB_BUTTON_INDEX_2:
	case XCB_BUTTON_INDEX_3:
	{
		const EMouseButton Button = (Event.detail == XCB_BUTTON_INDEX_1) ? EMouseButton::Left
			: (Event.detail == XCB_BUTTON_INDEX_2) ? EMouseButton::Middle
			: EMouseButton::Right;

		if (!bPressed)
		{
			DispatchMouseButtonUpMessage(Button);
			break;
		}

		DispatchMouseButtonDownMessage(Button, CursorPos);

		const size_t ButtonIndex = static_cast<size_t>(Button);
		if (IsDoubleClick(ButtonIndex, Event.time, Event.event_x, Event.event_y))
		{
			DispatchMouseButtonDoubleClickMessage(Button, CursorPos);
		}
		break;
	}
	case XCB_BUTTON_INDEX_4:
		if (bPressed)
		{
			DispatchMouseWheelMessage(kWheelNotch, CursorPos);
		}
		break;
	case XCB_BUTTON_INDEX_5:
		if (bPressed)
		{
			DispatchMouseWheelMessage(-kWheelNotch, CursorPos);
		}
		break;
	default:
		/// Buttons 6 and 7 are the horizontal wheel and 8 upwards are extra buttons. MessageHandler
		/// has no notion of either, so they are dropped rather than reported as something else.
		break;
	}
}

void LinuxApplication::HandleMotion(LinuxWindow& Window, const xcb_motion_notify_event_t& Event)
{
	(void)Window;

	/// Client coordinates, matching what WindowsApplication hands over: everything downstream -
	/// ImGui above all - works in the same space.
	DispatchMouseMoveMessage(Math::Vector2(static_cast<float>(Event.event_x), static_cast<float>(Event.event_y)));
}

void LinuxApplication::HandleConfigure(LinuxWindow& Window, const xcb_configure_notify_event_t& Event)
{
	/// An unmapped window reports a zero client area, which is not a size worth rendering at.
	if (Event.width == 0u || Event.height == 0u)
	{
		return;
	}

	/// The window manager is free to hand out something other than what was asked for, and the
	/// size of the swap chain has to be the one the server settled on.
	Window.OnResize(Event.width, Event.height);
	DispatchMainWindowResizedMessage(Event.width, Event.height);
}

void LinuxApplication::HandleClientMessage(LinuxWindow& Window, const xcb_client_message_event_t& Event)
{
	if (Event.type != Window.GetWmProtocolsAtom() ||
		Event.data.data32[0u] != Window.GetWmDeleteWindowAtom())
	{
		return;
	}

	/// The close button. Because WM_DELETE_WINDOW was put on WM_PROTOCOLS in the window there is no
	/// connection teardown to be surprised by: the application decides when to stop.
	DispatchAppQuitMessage();
	SetStatus(EStatus::Quit);
}

EKeyboardKey LinuxApplication::DecodeKeyboardKey(uint64_t KeyCode, int64_t Mask, KeyModifiers& Modifiers)
{
	/// Uses the mapping PumpWindow() last cached. It is keyed by connection, and that one is always
	/// refreshed right before an event is decoded.
	CollectModifiers(static_cast<uint32_t>(Mask), Modifiers);

	const bool bShifted = (static_cast<uint32_t>(Mask) & XCB_MOD_MASK_SHIFT) != 0;
	const uint32_t Keysym = m_KeyMap.GetKeysym(static_cast<uint8_t>(KeyCode), bShifted);

	return TranslateKeysym(Keysym);
}

void LinuxApplication::CollectModifiers(uint32_t State, KeyModifiers& Modifiers) const
{
	Modifiers = KeyModifiers{};

	/// The left/right split is only knowable from which keycode is actually down; the state mask
	/// below says nothing beyond "some shift".
	for (size_t KeyCode = 0u; KeyCode < m_PressedKeys.size(); ++KeyCode)
	{
		if (!m_PressedKeys[KeyCode])
		{
			continue;
		}

		switch (m_KeyMap.GetKeysym(static_cast<uint8_t>(KeyCode), false))
		{
		case XK_Shift_L:   Modifiers.LeftShift = true; break;
		case XK_Shift_R:   Modifiers.RightShift = true; break;
		case XK_Control_L: Modifiers.LeftCtrl = true; break;
		case XK_Control_R: Modifiers.RightCtrl = true; break;
		case XK_Alt_L:     Modifiers.LeftAlt = true; break;
		case XK_Alt_R:     Modifiers.RightAlt = true; break;
		case XK_Meta_L:
		case XK_Super_L:   Modifiers.LeftMenu = true; break;
		case XK_Meta_R:
		case XK_Super_R:   Modifiers.RightMenu = true; break;
		default:           break;
		}
	}

	/// A window that just gained focus can report state before anything was seen go down, in which
	/// case the mask is the only source and left is as good a guess as right.
	auto FallBackToLeft = [](bool bState, int& Count, bool& Left) {
		if (bState && Count == 0)
		{
			Left = true;
			Count = 1;
		}
	};

	int ShiftCount = (Modifiers.LeftShift ? 1 : 0) + (Modifiers.RightShift ? 1 : 0);
	FallBackToLeft((State & XCB_MOD_MASK_SHIFT) != 0, ShiftCount, Modifiers.LeftShift);

	int ControlCount = (Modifiers.LeftCtrl ? 1 : 0) + (Modifiers.RightCtrl ? 1 : 0);
	FallBackToLeft((State & XCB_MOD_MASK_CONTROL) != 0, ControlCount, Modifiers.LeftCtrl);

	int AltCount = (Modifiers.LeftAlt ? 1 : 0) + (Modifiers.RightAlt ? 1 : 0);
	FallBackToLeft((State & XCB_MOD_MASK_1) != 0, AltCount, Modifiers.LeftAlt);

	int MenuCount = (Modifiers.LeftMenu ? 1 : 0) + (Modifiers.RightMenu ? 1 : 0);
	FallBackToLeft((State & XCB_MOD_MASK_4) != 0, MenuCount, Modifiers.LeftMenu);

	Modifiers.CapsLock = (State & XCB_MOD_MASK_LOCK) != 0;
}

bool LinuxApplication::IsDoubleClick(size_t ButtonIndex, uint32_t Time, int16_t X, int16_t Y)
{
	const uint32_t Previous = m_LastClickTime[ButtonIndex];
	const bool bDouble =
		Previous != 0u &&
		Time > Previous &&
		(Time - Previous) <= kDoubleClickMilliseconds &&
		std::abs(static_cast<int>(X) - static_cast<int>(m_LastClickPositionX[ButtonIndex])) <= kDoubleClickSlop &&
		std::abs(static_cast<int>(Y) - static_cast<int>(m_LastClickPositionY[ButtonIndex])) <= kDoubleClickSlop;

	/// A double click consumes its press, so a third click does not start another pair.
	m_LastClickTime[ButtonIndex] = bDouble ? 0u : Time;
	m_LastClickPositionX[ButtonIndex] = X;
	m_LastClickPositionY[ButtonIndex] = Y;

	return bDouble;
}

#endif // PLATFORM_LINUX
