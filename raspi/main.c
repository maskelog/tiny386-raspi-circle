/*
 * tiny386 - Raspberry Pi Zero platform entry point
 *
 * Linux framebuffer + evdev input + ALSA audio
 * No X11/SDL dependency - runs directly from console
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <time.h>

#include "pc.h"
#include "osd/osd.h"

#include "fb.h"
#include "input.h"
#ifndef NO_ALSA
#include "audio.h"
#endif

/* ---- Platform HAL ---- */

uint32_t get_uticks(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint32_t)ts.tv_sec * 1000000 +
	       (uint32_t)ts.tv_nsec / 1000;
}

void *bigmalloc(size_t size)
{
	void *p = malloc(size);
	if (!p) {
		fprintf(stderr, "bigmalloc: failed to allocate %zu bytes\n",
			size);
		abort();
	}
	return p;
}

int load_rom(void *phys_mem, const char *file, uword addr, int backward)
{
	FILE *fp = fopen(file, "rb");
	if (fp == NULL) {
		fprintf(stderr, "load_rom: open %s failed: %s\n",
			file, strerror(errno));
		abort();
	}

	fseek(fp, 0, SEEK_END);
	int len = ftell(fp);
	fprintf(stderr, "load_rom: %s, len %d\n", file, len);
	rewind(fp);
	if (backward)
		fread(phys_mem + addr - len, 1, len, fp);
	else
		fread(phys_mem + addr, 1, len, fp);
	fclose(fp);
	return len;
}

/* ---- Console ---- */

typedef struct {
	int width, height;
	void *fb;		/* emulator framebuffer (32bpp) */
	PC *pc;
	OSD *osd;
	int osd_enabled;

	RaspiFB *raspifb;
	RaspiInput *input;
#ifndef NO_ALSA
	RaspiAudio *audio;
#endif
} Console;

static Console *g_console;
static volatile int g_running = 1;

/* used by OSD for sending key combos (Ctrl+Alt+Del, etc.) */
void console_send_kbd(void *opaque, int keypress, int keycode)
{
	Console *s = opaque;
	ps2_put_keycode(s->pc->kbd, keypress, keycode);
}

static void sighandler(int sig)
{
	(void)sig;
	g_running = 0;
}

/* ---- Keyboard/Mouse callbacks ---- */

#define KEYCODE_MAX 127
static uint8_t key_pressed[KEYCODE_MAX + 1];

static void key_callback(void *opaque, int keypress, int keycode)
{
	Console *s = opaque;

	if (keycode > 0 && keycode <= KEYCODE_MAX)
		key_pressed[keycode] = keypress;

	if (keypress) {
		/* Ctrl+[ -> toggle OSD */
		if (keycode == 0x1a && key_pressed[0x1d]) {
			s->osd_enabled = !s->osd_enabled;
			osd_attach_emulink(s->osd, s->pc->emulink);
			osd_attach_ide(s->osd, s->pc->ide, s->pc->ide2);
			s->pc->full_update = s->osd_enabled ? 1 : 2;
			return;
		}
		/* Ctrl+] -> (no mouse grab needed in framebuffer mode) */
		/* Ctrl+Alt+Del -> reboot */
		if (keycode == 0x6f &&
		    key_pressed[0x1d] && key_pressed[0x38]) {
			/* just forward the key combo normally */
		}
	}

	if (keycode) {
		if (s->osd_enabled)
			osd_handle_key(s->osd, keycode, keypress);
		else
			ps2_put_keycode(s->pc->kbd, keypress, keycode);
	}
}

static void mouse_callback(void *opaque, int dx, int dy, int dz,
			    int buttons)
{
	Console *s = opaque;
	if (s->osd_enabled) {
		/* OSD mouse handling would need absolute coords;
		 * skip for now in framebuffer mode */
	} else {
		ps2_mouse_event(s->pc->mouse, dx, dy, dz, buttons);
	}
}

/* ---- Display ---- */

static void redraw(void *opaque, int x, int y, int w, int h)
{
	Console *s = opaque;
	if (s->osd_enabled)
		osd_render(s->osd, s->fb, s->width, s->height,
			   s->width * 4);
	raspifb_update(s->raspifb, s->fb, s->width, s->height);
}

static void poll_events(void *opaque)
{
	Console *s = opaque;
	raspi_input_poll(s->input);
}

/* ---- Audio ---- */

#ifndef NO_ALSA
static void audio_callback(void *opaque, uint8_t *stream, int len)
{
	PC *pc = opaque;
	mixer_callback(pc, stream, len);
}
#endif

/* ---- Main ---- */

static Console *console_init(int width, int height)
{
	Console *s = calloc(1, sizeof(Console));
	s->osd = osd_init();
	s->osd_enabled = 0;
	s->width = width;
	s->height = height;
	s->fb = bigmalloc(width * height * 4);
	memset(s->fb, 0, width * height * 4);

	s->raspifb = raspifb_init(width, height);
	if (!s->raspifb) {
		fprintf(stderr, "Failed to initialize framebuffer\n");
		free(s->fb);
		free(s);
		return NULL;
	}

	s->input = raspi_input_init(key_callback, mouse_callback, s);
	if (!s->input)
		fprintf(stderr, "Warning: input init failed, "
			"keyboard/mouse unavailable\n");

	return s;
}

static void console_destroy(Console *s)
{
	if (!s)
		return;
#ifndef NO_ALSA
	raspi_audio_close(s->audio);
#endif
	raspi_input_close(s->input);
	raspifb_close(s->raspifb);
	free(s->fb);
	free(s);
}

int main(int argc, char *argv[])
{
	PCConfig conf;
	memset(&conf, 0, sizeof(conf));
	conf.linuxstart = "linuxstart.bin";
	conf.bios = "bios.bin";
	conf.vga_bios = "vgabios.bin";
	conf.mem_size = 32 * 1024 * 1024;
	conf.vga_mem_size = 4 * 1024 * 1024;
	conf.width = 720;
	conf.height = 480;
	conf.cpu_gen = 4;
	conf.fpu = 1;

	if (argc != 2) {
		fprintf(stderr, "Usage: %s <config.ini>\n", argv[0]);
		return 1;
	}

	int err = ini_parse(argv[1], parse_conf_ini, &conf);
	if (err) {
		fprintf(stderr, "ini_parse error %d\n", err);
		return err;
	}

	/* setup signal handler for clean exit */
	signal(SIGINT, sighandler);
	signal(SIGTERM, sighandler);

	Console *console = console_init(conf.width, conf.height);
	if (!console)
		return 1;
	g_console = console;

	PC *pc = pc_new(redraw, poll_events, console, console->fb, &conf);
	console->pc = pc;

	/* start audio after PC is created */
#ifndef NO_ALSA
	console->audio = raspi_audio_init(audio_callback, pc);
	if (!console->audio)
		fprintf(stderr, "Warning: audio init failed, "
			"sound unavailable\n");
#endif

	load_bios_and_reset(pc);
	pc->boot_start_time = get_uticks();

	fprintf(stderr, "tiny386 raspi: starting emulation "
		"(%ldMB RAM, %dx%d)\n",
		conf.mem_size / (1024 * 1024),
		conf.width, conf.height);

	/* main emulation loop */
	while (g_running && pc->shutdown_state != 8) {
		pc_step(pc);
	}

	fprintf(stderr, "tiny386 raspi: shutting down\n");
	console_destroy(console);
	return 0;
}
