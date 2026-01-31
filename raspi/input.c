#include "input.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <linux/input.h>

#define MAX_INPUT_DEVICES 8

struct RaspiInput {
	int kbd_fd[MAX_INPUT_DEVICES];
	int kbd_count;
	int mouse_fd[MAX_INPUT_DEVICES];
	int mouse_count;

	raspi_key_cb key_cb;
	raspi_mouse_cb mouse_cb;
	void *opaque;

	int mouse_buttons;
};

/*
 * Linux evdev keycodes to AT set 1 scancodes.
 * Linux input keycodes are essentially AT set 1 + 8 for codes < 128,
 * and extended codes for >= 128.
 */
static int evdev_to_scancode(int code)
{
	/* standard keys: Linux code = AT scancode + 8 (for X11 legacy) */
	/* but evdev uses raw kernel codes which are AT set 1 directly */
	if (code <= 0 || code > 255)
		return 0;

	/* most evdev codes map directly to AT scancodes */
	switch (code) {
	/* extended keys that need special mapping */
	case KEY_UP:		return 0x67;
	case KEY_DOWN:		return 0x6c;
	case KEY_LEFT:		return 0x69;
	case KEY_RIGHT:		return 0x6a;
	case KEY_HOME:		return 0x66;
	case KEY_END:		return 0x6b;
	case KEY_PAGEUP:	return 0x68;
	case KEY_PAGEDOWN:	return 0x6d;
	case KEY_INSERT:	return 0x6e;
	case KEY_DELETE:	return 0x6f;
	case KEY_KPSLASH:	return 0x62;
	case KEY_KPENTER:	return 0x60;
	case KEY_RIGHTCTRL:	return 0x61;
	case KEY_PAUSE:		return 0x77;
	case KEY_SYSRQ:		return 0x63;
	case KEY_RIGHTALT:	return 0x64;
	default:
		/* for standard keys (1-88), evdev codes match AT scancodes */
		if (code < 128)
			return code;
		return 0;
	}
}

static int is_keyboard_device(int fd)
{
	unsigned long evbit[2] = {0};
	if (ioctl(fd, EVIOCGBIT(0, sizeof(evbit)), evbit) < 0)
		return 0;
	/* must have EV_KEY */
	if (!(evbit[0] & (1 << EV_KEY)))
		return 0;

	unsigned long keybit[KEY_MAX / (8 * sizeof(long)) + 1];
	memset(keybit, 0, sizeof(keybit));
	if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybit)), keybit) < 0)
		return 0;

	/* check for some common keyboard keys */
	int has_a = keybit[KEY_A / (8 * sizeof(long))] &
		    (1UL << (KEY_A % (8 * sizeof(long))));
	int has_z = keybit[KEY_Z / (8 * sizeof(long))] &
		    (1UL << (KEY_Z % (8 * sizeof(long))));
	return has_a && has_z;
}

static int is_mouse_device(int fd)
{
	unsigned long evbit[2] = {0};
	if (ioctl(fd, EVIOCGBIT(0, sizeof(evbit)), evbit) < 0)
		return 0;
	/* must have EV_REL (relative motion) */
	if (!(evbit[0] & (1 << EV_REL)))
		return 0;

	unsigned long relbit[2] = {0};
	if (ioctl(fd, EVIOCGBIT(EV_REL, sizeof(relbit)), relbit) < 0)
		return 0;

	/* must have REL_X and REL_Y */
	return (relbit[0] & (1 << REL_X)) && (relbit[0] & (1 << REL_Y));
}

RaspiInput *raspi_input_init(raspi_key_cb key_cb, raspi_mouse_cb mouse_cb,
			     void *opaque)
{
	RaspiInput *inp = calloc(1, sizeof(RaspiInput));
	if (!inp)
		return NULL;

	inp->key_cb = key_cb;
	inp->mouse_cb = mouse_cb;
	inp->opaque = opaque;

	/* scan /dev/input/event* for keyboard and mouse devices */
	DIR *dir = opendir("/dev/input");
	if (!dir) {
		perror("raspi_input: opendir /dev/input");
		free(inp);
		return NULL;
	}

	struct dirent *ent;
	while ((ent = readdir(dir)) != NULL) {
		if (strncmp(ent->d_name, "event", 5) != 0)
			continue;

		char path[256];
		snprintf(path, sizeof(path), "/dev/input/%s", ent->d_name);

		int fd = open(path, O_RDONLY | O_NONBLOCK);
		if (fd < 0)
			continue;

		char name[256] = "unknown";
		ioctl(fd, EVIOCGNAME(sizeof(name)), name);

		if (is_keyboard_device(fd) &&
		    inp->kbd_count < MAX_INPUT_DEVICES) {
			inp->kbd_fd[inp->kbd_count++] = fd;
			fprintf(stderr, "raspi_input: keyboard [%s] %s\n",
				path, name);
			/* try to grab exclusively */
			ioctl(fd, EVIOCGRAB, 1);
		} else if (is_mouse_device(fd) &&
			   inp->mouse_count < MAX_INPUT_DEVICES) {
			inp->mouse_fd[inp->mouse_count++] = fd;
			fprintf(stderr, "raspi_input: mouse [%s] %s\n",
				path, name);
			ioctl(fd, EVIOCGRAB, 1);
		} else {
			close(fd);
		}
	}
	closedir(dir);

	if (inp->kbd_count == 0)
		fprintf(stderr, "raspi_input: no keyboard found\n");
	if (inp->mouse_count == 0)
		fprintf(stderr, "raspi_input: no mouse found\n");

	return inp;
}

void raspi_input_close(RaspiInput *inp)
{
	if (!inp)
		return;
	for (int i = 0; i < inp->kbd_count; i++) {
		ioctl(inp->kbd_fd[i], EVIOCGRAB, 0);
		close(inp->kbd_fd[i]);
	}
	for (int i = 0; i < inp->mouse_count; i++) {
		ioctl(inp->mouse_fd[i], EVIOCGRAB, 0);
		close(inp->mouse_fd[i]);
	}
	free(inp);
}

void raspi_input_poll(RaspiInput *inp)
{
	struct input_event ev;

	/* poll keyboards */
	for (int i = 0; i < inp->kbd_count; i++) {
		while (read(inp->kbd_fd[i], &ev, sizeof(ev)) == sizeof(ev)) {
			if (ev.type != EV_KEY)
				continue;
			/* ev.value: 0=up, 1=down, 2=repeat */
			if (ev.value == 2)
				continue;  /* ignore autorepeat */
			int scancode = evdev_to_scancode(ev.code);
			if (scancode && inp->key_cb)
				inp->key_cb(inp->opaque, ev.value, scancode);
		}
	}

	/* poll mice */
	for (int i = 0; i < inp->mouse_count; i++) {
		int dx = 0, dy = 0, dz = 0;
		int btn_changed = 0;

		while (read(inp->mouse_fd[i], &ev, sizeof(ev)) == sizeof(ev)) {
			switch (ev.type) {
			case EV_REL:
				switch (ev.code) {
				case REL_X: dx += ev.value; break;
				case REL_Y: dy += ev.value; break;
				case REL_WHEEL: dz -= ev.value; break;
				}
				break;
			case EV_KEY:
				btn_changed = 1;
				switch (ev.code) {
				case BTN_LEFT:
					if (ev.value)
						inp->mouse_buttons |= 1;
					else
						inp->mouse_buttons &= ~1;
					break;
				case BTN_RIGHT:
					if (ev.value)
						inp->mouse_buttons |= 2;
					else
						inp->mouse_buttons &= ~2;
					break;
				case BTN_MIDDLE:
					if (ev.value)
						inp->mouse_buttons |= 4;
					else
						inp->mouse_buttons &= ~4;
					break;
				}
				break;
			case EV_SYN:
				if ((dx || dy || dz || btn_changed) &&
				    inp->mouse_cb) {
					inp->mouse_cb(inp->opaque,
						      dx, dy, dz,
						      inp->mouse_buttons);
					dx = 0;
					dy = 0;
					dz = 0;
					btn_changed = 0;
				}
				break;
			}
		}

		/* flush remaining motion */
		if ((dx || dy || dz || btn_changed) && inp->mouse_cb) {
			inp->mouse_cb(inp->opaque, dx, dy, dz,
				      inp->mouse_buttons);
		}
	}
}
