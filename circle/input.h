#ifndef CIRCLE_INPUT_H
#define CIRCLE_INPUT_H

#include <circle/usb/usbkeyboard.h>
#include <circle/input/mouse.h>
#include <circle/devicenameservice.h>
#include <circle/types.h>

/* Callback types matching raspi/input.h */
typedef void (*circle_key_cb)(void *opaque, int keypress, int keycode);
typedef void (*circle_mouse_cb)(void *opaque, int dx, int dy, int dz,
				int buttons);

class CircleInput
{
public:
	CircleInput(void);
	~CircleInput(void);

	void SetKeyCallback(circle_key_cb cb, void *opaque);
	void SetMouseCallback(circle_mouse_cb cb, void *opaque);

	/* Try to find and attach USB keyboard/mouse devices */
	void Initialize(void);

	/* Check for newly plugged USB devices */
	void UpdateDevices(void);

private:
	/* Circle USB keyboard raw handler (static for C callback) */
	static void KeyStatusHandlerRaw(unsigned char ucModifiers,
					const unsigned char RawKeys[6]);
	/* Circle mouse handler (via CMouseDevice "mouse1") */
	static void MouseStatusHandler(unsigned nButtons,
				       int nDisplacementX,
				       int nDisplacementY,
				       int nWheelMove);

	void ProcessKeyChange(unsigned char ucModifiers,
			      const unsigned char RawKeys[6]);

	CUSBKeyboardDevice *m_pKeyboard;
	CMouseDevice *m_pMouse;

	/* previous keyboard state for detecting transitions */
	unsigned char m_ucPrevModifiers;
	unsigned char m_PrevKeys[6];

	/* key pressed state tracking (indexed by AT scancode) */
	u8 m_KeyState[128];

	/* callbacks */
	circle_key_cb m_pKeyCallback;
	circle_mouse_cb m_pMouseCallback;
	void *m_pCallbackOpaque;

	/* singleton for static callbacks */
	static CircleInput *s_pThis;
};

#endif /* CIRCLE_INPUT_H */
