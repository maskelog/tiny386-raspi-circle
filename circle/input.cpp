/*
 * tiny386 Circle port - USB keyboard/mouse input
 *
 * Replaces raspi/input.c (Linux evdev) with Circle's USB HID drivers.
 * Converts USB HID Usage IDs to AT Set 1 scancodes using the mapping
 * table in usbhid_keycodes.h.
 *
 * Circle's keyboard raw handler delivers the full key state each time,
 * so we diff against the previous state to generate press/release events.
 */

#include "input.h"
#include "usbhid_keycodes.h"
#include <circle/logger.h>
#include <circle/devicenameservice.h>
#include <string.h>

static const char s_LogFrom[] = "input";

CircleInput *CircleInput::s_pThis = 0;

CircleInput::CircleInput(void)
	: m_pKeyboard(0),
	  m_pMouse(0),
	  m_ucPrevModifiers(0),
	  m_pKeyCallback(0),
	  m_pMouseCallback(0),
	  m_pCallbackOpaque(0)
{
	s_pThis = this;
	memset(m_PrevKeys, 0, sizeof(m_PrevKeys));
	memset(m_KeyState, 0, sizeof(m_KeyState));
}

CircleInput::~CircleInput(void)
{
	s_pThis = 0;
}

void CircleInput::SetKeyCallback(circle_key_cb cb, void *opaque)
{
	m_pKeyCallback = cb;
	m_pCallbackOpaque = opaque;
}

void CircleInput::SetMouseCallback(circle_mouse_cb cb, void *opaque)
{
	m_pMouseCallback = cb;
	m_pCallbackOpaque = opaque;
}

void CircleInput::Initialize(void)
{
	/* find USB keyboard device */
	m_pKeyboard = (CUSBKeyboardDevice *)
		CDeviceNameService::Get()->GetDevice("ukbd1", FALSE);
	if (m_pKeyboard) {
		m_pKeyboard->RegisterKeyStatusHandlerRaw(KeyStatusHandlerRaw);
		CLogger::Get()->Write(s_LogFrom, LogNotice,
				      "USB keyboard attached");
	} else {
		CLogger::Get()->Write(s_LogFrom, LogWarning,
				      "No USB keyboard found");
	}

	/* find mouse device (CMouseDevice wraps USB mouse) */
	m_pMouse = (CMouseDevice *)
		CDeviceNameService::Get()->GetDevice("mouse1", FALSE);
	if (m_pMouse) {
		m_pMouse->RegisterStatusHandler(MouseStatusHandler);
		CLogger::Get()->Write(s_LogFrom, LogNotice,
				      "USB mouse attached");
	} else {
		CLogger::Get()->Write(s_LogFrom, LogNotice,
				      "No USB mouse found (optional)");
	}
}

void CircleInput::UpdateDevices(void)
{
	/* check for newly plugged keyboard */
	if (!m_pKeyboard) {
		m_pKeyboard = (CUSBKeyboardDevice *)
			CDeviceNameService::Get()->GetDevice("ukbd1", FALSE);
		if (m_pKeyboard) {
			m_pKeyboard->RegisterKeyStatusHandlerRaw(
				KeyStatusHandlerRaw);
			CLogger::Get()->Write(s_LogFrom, LogNotice,
					      "USB keyboard hotplugged");
		}
	}

	/* check for newly plugged mouse */
	if (!m_pMouse) {
		m_pMouse = (CMouseDevice *)
			CDeviceNameService::Get()->GetDevice("mouse1", FALSE);
		if (m_pMouse) {
			m_pMouse->RegisterStatusHandler(MouseStatusHandler);
			CLogger::Get()->Write(s_LogFrom, LogNotice,
					      "USB mouse hotplugged");
		}
	}
}

/*
 * Static keyboard handler called by Circle's USB stack.
 *
 * ucModifiers: bitmask of modifier keys (Ctrl, Shift, Alt, GUI)
 * RawKeys[6]: up to 6 simultaneously pressed non-modifier keys (HID usage IDs)
 *
 * We compare against previous state to generate press/release events.
 */
void CircleInput::KeyStatusHandlerRaw(unsigned char ucModifiers,
				      const unsigned char RawKeys[6])
{
	if (!s_pThis)
		return;
	s_pThis->ProcessKeyChange(ucModifiers, RawKeys);
}

void CircleInput::ProcessKeyChange(unsigned char ucModifiers,
				   const unsigned char RawKeys[6])
{
	if (!m_pKeyCallback)
		return;

	/* 1. Process modifier key changes */
	unsigned char modDiff = ucModifiers ^ m_ucPrevModifiers;
	for (unsigned i = 0; i < NUM_MODIFIERS; i++) {
		if (!(modDiff & modifier_map[i].mask))
			continue;
		if (modifier_map[i].scancode == 0)
			continue;

		int pressed = (ucModifiers & modifier_map[i].mask) ? 1 : 0;
		unsigned char sc = modifier_map[i].scancode;

		if (sc < sizeof(m_KeyState))
			m_KeyState[sc] = pressed;

		m_pKeyCallback(m_pCallbackOpaque, pressed, sc);
	}
	m_ucPrevModifiers = ucModifiers;

	/* 2. Detect released keys: keys in prev but not in current */
	for (int i = 0; i < 6; i++) {
		unsigned char prevKey = m_PrevKeys[i];
		if (prevKey == 0)
			continue;

		int found = 0;
		for (int j = 0; j < 6; j++) {
			if (RawKeys[j] == prevKey) {
				found = 1;
				break;
			}
		}

		if (!found) {
			unsigned char sc = (prevKey < sizeof(hid_to_at_scancode))
				? hid_to_at_scancode[prevKey] : 0;
			if (sc) {
				if (sc < sizeof(m_KeyState))
					m_KeyState[sc] = 0;
				m_pKeyCallback(m_pCallbackOpaque, 0, sc);
			}
		}
	}

	/* 3. Detect newly pressed keys: keys in current but not in prev */
	for (int i = 0; i < 6; i++) {
		unsigned char curKey = RawKeys[i];
		if (curKey == 0)
			continue;

		int found = 0;
		for (int j = 0; j < 6; j++) {
			if (m_PrevKeys[j] == curKey) {
				found = 1;
				break;
			}
		}

		if (!found) {
			unsigned char sc = (curKey < sizeof(hid_to_at_scancode))
				? hid_to_at_scancode[curKey] : 0;
			if (sc) {
				if (sc < sizeof(m_KeyState))
					m_KeyState[sc] = 1;
				m_pKeyCallback(m_pCallbackOpaque, 1, sc);
			}
		}
	}

	/* 4. Save current state */
	memcpy(m_PrevKeys, RawKeys, 6);
}

/*
 * Static mouse handler called by Circle's USB stack.
 *
 * Relative motion (dx, dy, wheel) + button bitmask.
 * Button mapping matches PS/2: bit0=left, bit1=right, bit2=middle.
 */
void CircleInput::MouseStatusHandler(unsigned nButtons,
				     int nDisplacementX,
				     int nDisplacementY,
				     int nWheelMove)
{
	if (!s_pThis || !s_pThis->m_pMouseCallback)
		return;

	/* Circle button bits: 0=left, 1=right, 2=middle
	 * PS/2 expects same layout, direct pass-through */
	int buttons = (int)nButtons & 0x07;

	s_pThis->m_pMouseCallback(s_pThis->m_pCallbackOpaque,
				  nDisplacementX, nDisplacementY,
				  -nWheelMove, buttons);
}
