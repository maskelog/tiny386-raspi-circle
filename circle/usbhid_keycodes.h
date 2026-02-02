/*
 * USB HID Usage ID to AT Set 1 Scancode mapping table
 *
 * HID Usage Page 0x07 (Keyboard/Keypad) -> AT Set 1 scancodes
 * Used by the Circle bare metal port for USB keyboard input.
 *
 * AT Set 1 scancodes match what ps2_put_keycode() in i8042.c expects.
 * Extended keys (arrows, delete, etc.) use the same codes as the
 * raspi port's evdev_to_scancode() in raspi/input.c.
 */

#ifndef USBHID_KEYCODES_H
#define USBHID_KEYCODES_H

/*
 * Index: USB HID Usage ID (0x00 - 0xE7)
 * Value: AT Set 1 scancode (0 = no mapping)
 *
 * Modifier keys (0xE0-0xE7) are handled separately via ucModifiers bitmask.
 */
static const unsigned char hid_to_at_scancode[256] = {
	/* 0x00 */ 0x00,  /* Reserved (no event) */
	/* 0x01 */ 0x00,  /* ErrorRollOver */
	/* 0x02 */ 0x00,  /* POSTFail */
	/* 0x03 */ 0x00,  /* ErrorUndefined */
	/* 0x04 */ 0x1e,  /* A */
	/* 0x05 */ 0x30,  /* B */
	/* 0x06 */ 0x2e,  /* C */
	/* 0x07 */ 0x20,  /* D */
	/* 0x08 */ 0x12,  /* E */
	/* 0x09 */ 0x21,  /* F */
	/* 0x0A */ 0x22,  /* G */
	/* 0x0B */ 0x23,  /* H */
	/* 0x0C */ 0x17,  /* I */
	/* 0x0D */ 0x24,  /* J */
	/* 0x0E */ 0x25,  /* K */
	/* 0x0F */ 0x26,  /* L */
	/* 0x10 */ 0x32,  /* M */
	/* 0x11 */ 0x31,  /* N */
	/* 0x12 */ 0x18,  /* O */
	/* 0x13 */ 0x19,  /* P */
	/* 0x14 */ 0x10,  /* Q */
	/* 0x15 */ 0x13,  /* R */
	/* 0x16 */ 0x1f,  /* S */
	/* 0x17 */ 0x14,  /* T */
	/* 0x18 */ 0x16,  /* U */
	/* 0x19 */ 0x2f,  /* V */
	/* 0x1A */ 0x11,  /* W */
	/* 0x1B */ 0x2d,  /* X */
	/* 0x1C */ 0x15,  /* Y */
	/* 0x1D */ 0x2c,  /* Z */
	/* 0x1E */ 0x02,  /* 1 */
	/* 0x1F */ 0x03,  /* 2 */
	/* 0x20 */ 0x04,  /* 3 */
	/* 0x21 */ 0x05,  /* 4 */
	/* 0x22 */ 0x06,  /* 5 */
	/* 0x23 */ 0x07,  /* 6 */
	/* 0x24 */ 0x08,  /* 7 */
	/* 0x25 */ 0x09,  /* 8 */
	/* 0x26 */ 0x0a,  /* 9 */
	/* 0x27 */ 0x0b,  /* 0 */
	/* 0x28 */ 0x1c,  /* Enter */
	/* 0x29 */ 0x01,  /* Escape */
	/* 0x2A */ 0x0e,  /* Backspace */
	/* 0x2B */ 0x0f,  /* Tab */
	/* 0x2C */ 0x39,  /* Space */
	/* 0x2D */ 0x0c,  /* - (Minus) */
	/* 0x2E */ 0x0d,  /* = (Equal) */
	/* 0x2F */ 0x1a,  /* [ (Left Bracket) */
	/* 0x30 */ 0x1b,  /* ] (Right Bracket) */
	/* 0x31 */ 0x2b,  /* \ (Backslash) */
	/* 0x32 */ 0x2b,  /* # (Non-US, same as backslash) */
	/* 0x33 */ 0x27,  /* ; (Semicolon) */
	/* 0x34 */ 0x28,  /* ' (Apostrophe) */
	/* 0x35 */ 0x29,  /* ` (Grave Accent) */
	/* 0x36 */ 0x33,  /* , (Comma) */
	/* 0x37 */ 0x34,  /* . (Period) */
	/* 0x38 */ 0x35,  /* / (Slash) */
	/* 0x39 */ 0x3a,  /* Caps Lock */
	/* 0x3A */ 0x3b,  /* F1 */
	/* 0x3B */ 0x3c,  /* F2 */
	/* 0x3C */ 0x3d,  /* F3 */
	/* 0x3D */ 0x3e,  /* F4 */
	/* 0x3E */ 0x3f,  /* F5 */
	/* 0x3F */ 0x40,  /* F6 */
	/* 0x40 */ 0x41,  /* F7 */
	/* 0x41 */ 0x42,  /* F8 */
	/* 0x42 */ 0x43,  /* F9 */
	/* 0x43 */ 0x44,  /* F10 */
	/* 0x44 */ 0x57,  /* F11 */
	/* 0x45 */ 0x58,  /* F12 */
	/* 0x46 */ 0x63,  /* Print Screen (SysRq) */
	/* 0x47 */ 0x46,  /* Scroll Lock */
	/* 0x48 */ 0x77,  /* Pause */
	/* 0x49 */ 0x6e,  /* Insert */
	/* 0x4A */ 0x66,  /* Home */
	/* 0x4B */ 0x68,  /* Page Up */
	/* 0x4C */ 0x6f,  /* Delete */
	/* 0x4D */ 0x6b,  /* End */
	/* 0x4E */ 0x6d,  /* Page Down */
	/* 0x4F */ 0x6a,  /* Right Arrow */
	/* 0x50 */ 0x69,  /* Left Arrow */
	/* 0x51 */ 0x6c,  /* Down Arrow */
	/* 0x52 */ 0x67,  /* Up Arrow */
	/* 0x53 */ 0x45,  /* Num Lock */
	/* 0x54 */ 0x62,  /* Keypad / */
	/* 0x55 */ 0x37,  /* Keypad * */
	/* 0x56 */ 0x4a,  /* Keypad - */
	/* 0x57 */ 0x4e,  /* Keypad + */
	/* 0x58 */ 0x60,  /* Keypad Enter */
	/* 0x59 */ 0x4f,  /* Keypad 1 / End */
	/* 0x5A */ 0x50,  /* Keypad 2 / Down */
	/* 0x5B */ 0x51,  /* Keypad 3 / PgDn */
	/* 0x5C */ 0x4b,  /* Keypad 4 / Left */
	/* 0x5D */ 0x4c,  /* Keypad 5 */
	/* 0x5E */ 0x4d,  /* Keypad 6 / Right */
	/* 0x5F */ 0x47,  /* Keypad 7 / Home */
	/* 0x60 */ 0x48,  /* Keypad 8 / Up */
	/* 0x61 */ 0x49,  /* Keypad 9 / PgUp */
	/* 0x62 */ 0x52,  /* Keypad 0 / Insert */
	/* 0x63 */ 0x53,  /* Keypad . / Delete */
	/* 0x64 */ 0x56,  /* Non-US \ */
	/* 0x65 */ 0x00,  /* Application (Menu) - no standard AT code */
	/* 0x66 */ 0x00,  /* Power */
	/* 0x67 */ 0x00,  /* Keypad = */
	/* 0x68-0xFF: unused, zero-filled */
};

/*
 * Modifier key bit positions in the ucModifiers byte.
 * Maps to AT Set 1 scancodes for the modifier keys.
 */
#define HID_MOD_LEFT_CTRL   0x01
#define HID_MOD_LEFT_SHIFT  0x02
#define HID_MOD_LEFT_ALT    0x04
#define HID_MOD_LEFT_GUI    0x08
#define HID_MOD_RIGHT_CTRL  0x10
#define HID_MOD_RIGHT_SHIFT 0x20
#define HID_MOD_RIGHT_ALT   0x40
#define HID_MOD_RIGHT_GUI   0x80

/* AT Set 1 scancodes for modifier keys */
#define AT_SCANCODE_LCTRL   0x1d
#define AT_SCANCODE_LSHIFT  0x2a
#define AT_SCANCODE_LALT    0x38
#define AT_SCANCODE_RCTRL   0x61
#define AT_SCANCODE_RSHIFT  0x36
#define AT_SCANCODE_RALT    0x64

/* Modifier bit -> AT scancode mapping table (8 entries) */
static const struct {
	unsigned char mask;
	unsigned char scancode;
} modifier_map[] = {
	{ HID_MOD_LEFT_CTRL,   AT_SCANCODE_LCTRL  },
	{ HID_MOD_LEFT_SHIFT,  AT_SCANCODE_LSHIFT },
	{ HID_MOD_LEFT_ALT,    AT_SCANCODE_LALT   },
	{ HID_MOD_LEFT_GUI,    0x00               },  /* no AT equivalent */
	{ HID_MOD_RIGHT_CTRL,  AT_SCANCODE_RCTRL  },
	{ HID_MOD_RIGHT_SHIFT, AT_SCANCODE_RSHIFT },
	{ HID_MOD_RIGHT_ALT,   AT_SCANCODE_RALT   },
	{ HID_MOD_RIGHT_GUI,   0x00               },  /* no AT equivalent */
};
#define NUM_MODIFIERS (sizeof(modifier_map) / sizeof(modifier_map[0]))

#endif /* USBHID_KEYCODES_H */
