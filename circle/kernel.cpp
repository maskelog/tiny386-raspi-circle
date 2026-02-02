/*
 * tiny386 Circle port - CKernel implementation
 *
 * Main entry point for the bare metal Raspberry Pi port.
 * Structure mirrors raspi/main.c with Circle API replacements:
 *
 *   Linux framebuffer -> CBcmFrameBuffer (via CircleDisplay)
 *   Linux evdev       -> CUSBKeyboardDevice/CUSBMouseDevice (via CircleInput)
 *   Linux ALSA        -> (not implemented, future work)
 *   POSIX file I/O    -> Circle FAT filesystem + newlib stdio
 *   clock_gettime     -> CTimer::GetClockTicks()
 */

#include "kernel.h"

#include <circle/machineinfo.h>
#include <circle/util.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char s_LogFrom[] = "kernel";

CKernel *CKernel::s_pThis = 0;

static FILE *fopen_with_root_fallback(const char *path, const char *mode)
{
	FILE *fp = fopen(path, mode);
	if (fp || !path || path[0] == '/')
		return fp;

	char alt[256];
	int n = snprintf(alt, sizeof(alt), "/%s", path);
	if (n <= 0 || n >= (int)sizeof(alt))
		return fp;

	return fopen(alt, mode);
}

static int file_exists(const char *path)
{
	FILE *fp = fopen_with_root_fallback(path, "rb");
	CLogger::Get()->Write("fs", LogNotice, "file_exists: %s => %s",
			      path ? path : "(null)", fp ? "OK" : "FAIL");
	if (!fp) return 0;
	fclose(fp);
	return 1;
}

/* ---- Keyboard/Mouse callbacks ---- */
/* These match the callback signatures in raspi/main.c:103-145 */

static void key_callback(void *opaque, int keypress, int keycode)
{
	CKernel *k = (CKernel *)opaque;
	u8 *key_state = k->GetKeyState();

	if (keycode > 0 && keycode < 128)
		key_state[keycode] = keypress;

	if (keypress) {
		/* Ctrl+[ -> toggle OSD (same as raspi/main.c:112) */
		if (keycode == 0x1a && key_state[0x1d]) {
			k->ToggleOSD();
			return;
		}
	}

	if (keycode) {
		if (k->IsOSDEnabled())
			osd_handle_key(k->GetOSD(), keycode, keypress);
		else
			ps2_put_keycode(k->GetPC()->kbd, keypress, keycode);
	}
}

static void mouse_callback(void *opaque, int dx, int dy, int dz, int buttons)
{
	CKernel *k = (CKernel *)opaque;
	if (!k->IsOSDEnabled())
		ps2_mouse_event(k->GetPC()->mouse, dx, dy, dz, buttons);
}

/* ---- Display callback ---- */
/* Called from pc_step -> vga_refresh when VGA output changes */

static void redraw(void *opaque, int x, int y, int w, int h)
{
	CKernel *k = (CKernel *)opaque;
	int emu_w = k->GetEmuWidth();
	int emu_h = k->GetEmuHeight();

	if (k->IsOSDEnabled())
		osd_render(k->GetOSD(), k->GetFramebuffer(),
			   emu_w, emu_h, emu_w * 4);

	k->GetDisplay()->Update(k->GetFramebuffer(), emu_w, emu_h);
}

/* ---- Poll callback ---- */
/* Called from pc_step to process input events */

static void poll_events(void *opaque)
{
	CKernel *k = (CKernel *)opaque;
	k->UpdateUSB();
}

/* ---- CKernel ---- */

CKernel::CKernel(void)
	: m_Screen(m_Options.GetWidth(), m_Options.GetHeight()),
	  m_Timer(&m_Interrupt),
	  m_Logger(m_Options.GetLogLevel(), &m_Timer),
	  m_DWHCI(&m_Interrupt, &m_Timer, TRUE),
	  m_EMMC(&m_Interrupt, &m_Timer, &m_ActLED),
	  m_pDisplay(0),
	  m_pInput(0),
	  m_pPC(0),
	  m_pOSD(0),
	  m_nOSDEnabled(0),
	  m_pFramebuffer(0)
{
	s_pThis = this;
	memset(&m_Config, 0, sizeof(m_Config));
	memset(m_KeyState, 0, sizeof(m_KeyState));
}

CKernel::~CKernel(void)
{
	delete m_pDisplay;
	delete m_pInput;
	s_pThis = 0;
}

void CKernel::ShowError(const char *msg, int code)
{
	char buf[160];
	int n = snprintf(buf, sizeof(buf), "ERROR: %s (%d)\n", msg, code);
	if (n < 0) return;
	if (!m_Screen.GetFrameBuffer()) {
		if (!m_Screen.Initialize()) return;
	}
	size_t len = (size_t)n;
	if (len >= sizeof(buf)) len = sizeof(buf) - 1;
	m_Screen.Write(buf, (unsigned)len);
}

void CKernel::ToggleOSD(void)
{
	m_nOSDEnabled = !m_nOSDEnabled;
	osd_attach_emulink(m_pOSD, m_pPC->emulink);
	osd_attach_ide(m_pOSD, m_pPC->ide, m_pPC->ide2);
	m_pPC->full_update = m_nOSDEnabled ? 1 : 2;
}

void CKernel::UpdateUSB(void)
{
	boolean bUpdated = m_DWHCI.UpdatePlugAndPlay();
	if (bUpdated)
		m_pInput->UpdateDevices();
}

boolean CKernel::MountFileSystem(void)
{
	if (!m_EMMC.Initialize()) {
		m_Logger.Write(s_LogFrom, LogError,
			       "Failed to initialize SD card");
		if (m_pDisplay) m_pDisplay->DebugFill(0xFFFF8000); /* orange */
		ShowError("SD init failed", 1);
		return FALSE;
	}

	FRESULT res = f_mount(&m_FatFs, "SD:", 1);
	if (res != FR_OK) {
		m_Logger.Write(s_LogFrom, LogError,
			       "Failed to mount FAT filesystem (FR=%d)", res);
		if (m_pDisplay) m_pDisplay->DebugFill(0xFFFFFF00); /* yellow */
		ShowError("FAT mount failed", (int)res);
		return FALSE;
	}

	m_Logger.Write(s_LogFrom, LogNotice, "FAT filesystem mounted");
	return TRUE;
}

boolean CKernel::ParseConfig(void)
{
	/* defaults matching conf/raspi.ini */
	m_Config.linuxstart = "linuxstart.bin";
	m_Config.bios = "bios.bin";
	m_Config.vga_bios = "vgabios.bin";
	m_Config.mem_size = 32 * 1024 * 1024;
	m_Config.vga_mem_size = 4 * 1024 * 1024;
	m_Config.width = 720;
	m_Config.height = 480;
	m_Config.cpu_gen = 4;
	m_Config.fpu = 1;

	int err = ini_parse("tiny386.ini", parse_conf_ini, &m_Config);
	if (err) {
		m_Logger.Write(s_LogFrom, LogWarning,
			       "ini_parse error %d, using defaults", err);
	} else {
		m_Logger.Write(s_LogFrom, LogNotice,
			       "Config: %ldMB RAM, %dx%d, CPU gen %d",
			       m_Config.mem_size / (1024 * 1024),
			       m_Config.width, m_Config.height,
			       m_Config.cpu_gen);
	}

	return TRUE;
}

boolean CKernel::Initialize(void)
{
	boolean bOK = TRUE;

	/* Circle system initialization (order matters) */
	/* Use UART for logging to avoid HDMI framebuffer conflicts. */
	if (bOK) bOK = m_Screen.Initialize();
	if (bOK) bOK = m_Serial.Initialize(115200);
	if (bOK) bOK = m_Logger.Initialize(&m_Serial);
	if (bOK) bOK = m_Interrupt.Initialize();
	if (bOK) bOK = m_Timer.Initialize();

	/* USB host controller */
	if (bOK) bOK = m_DWHCI.Initialize();

	/* SD card and filesystem */
	if (bOK) bOK = MountFileSystem();

	/* parse emulator configuration from SD card */
	if (bOK) bOK = ParseConfig();

	/* DEBUG: print parsed config strings */
	if (bOK) {
		CLogger::Get()->Write("cfg", LogNotice, "bios=%s", m_Config.bios ? m_Config.bios : "(null)");
		CLogger::Get()->Write("cfg", LogNotice, "vga_bios=%s", m_Config.vga_bios ? m_Config.vga_bios : "(null)");
		CLogger::Get()->Write("cfg", LogNotice, "hda=%s", m_Config.disks[0] ? m_Config.disks[0] : "(null)");
		CLogger::Get()->Write("cfg", LogNotice, "linuxstart=%s", m_Config.linuxstart ? m_Config.linuxstart : "(null)");
	}

	/* DEBUG: dump tiny386.ini (first 512 bytes) */
	if (bOK) {
		FILE *fp = fopen_with_root_fallback("tiny386.ini", "rb");
		if (fp) {
			char buf[513];
			size_t n = fread(buf, 1, 512, fp);
			buf[n] = '\0';
			fclose(fp);
			CLogger::Get()->Write("cfg", LogNotice, "tiny386.ini dump:\n%s", buf);
		} else {
			CLogger::Get()->Write("cfg", LogWarning, "tiny386.ini open failed for dump");
		}
	}

	/* initialize HDMI display */
	if (bOK) {
		m_pDisplay = new CircleDisplay(m_Config.width, m_Config.height);
		bOK = m_pDisplay->Initialize();
		if (bOK) {
			/* DEBUG: blue screen after display init */
			m_pDisplay->DebugFill(0xFF0000FF);
		}
	}

	/* DEBUG: list root directory over UART */
	if (bOK) {
		DIR dir;
		FILINFO info;
		FRESULT res = f_findfirst(&dir, &info, "SD:/", "*");
		CLogger::Get()->Write("fs", LogNotice, "root list: FR=%d", (int)res);
		while (res == FR_OK && info.fname[0]) {
			CLogger::Get()->Write("fs", LogNotice, "root: %s", info.fname);
			res = f_findnext(&dir, &info);
		}
		f_closedir(&dir);
	}

	/* DEBUG: verify required files on SD card */
	if (bOK && m_pDisplay) {
		if (!file_exists(m_Config.bios)) {
			m_pDisplay->DebugFill(0xFFFF0000); /* red */
			ShowError("Missing bios.bin", 101);
			while (1) {}
		}
		if (!file_exists(m_Config.vga_bios)) {
			m_pDisplay->DebugFill(0xFF0000AA); /* blue */
			ShowError("Missing vgabios.bin", 102);
			while (1) {}
		}
		if (m_Config.disks[0] && m_Config.disks[0][0]) {
			if (!file_exists(m_Config.disks[0])) {
				m_pDisplay->DebugFill(0xFF00FFFF); /* cyan */
				ShowError("Missing disk image", 103);
				while (1) {}
			}
		}
	}

	/* initialize USB input */
	if (bOK) {
		m_pInput = new CircleInput();
		m_pInput->SetKeyCallback(key_callback, this);
		m_pInput->SetMouseCallback(mouse_callback, this);
		m_pInput->Initialize();
	}

	/* allocate emulator framebuffer */
	if (bOK) {
		int fb_size = m_Config.width * m_Config.height * 4;
		m_pFramebuffer = (u8 *)malloc(fb_size);
		if (!m_pFramebuffer) {
			m_Logger.Write(s_LogFrom, LogError,
				       "Failed to allocate framebuffer");
			bOK = FALSE;
		} else {
			memset(m_pFramebuffer, 0, fb_size);
			/* DEBUG: green screen after framebuffer alloc */
			if (m_pDisplay)
				m_pDisplay->DebugFill(0xFF00FF00);
		}
	}

	/* initialize OSD */
	if (bOK)
		m_pOSD = osd_init();

	/* create the PC emulator */
	if (bOK) {
		m_pPC = pc_new(redraw, poll_events, this,
			       m_pFramebuffer, &m_Config);
		if (!m_pPC) {
			m_Logger.Write(s_LogFrom, LogError,
				       "Failed to create PC emulator");
			bOK = FALSE;
		}
		else if (m_pDisplay) {
			/* DEBUG: yellow screen after pc_new */
			m_pDisplay->DebugFill(0xFFFFFF00);
		}
	}

	/* load BIOS and reset CPU */
	if (bOK)
	{
		load_bios_and_reset(m_pPC);
		if (m_pDisplay)
			m_pDisplay->DebugFill(0xFFFF00FF); /* magenta */
	}

	return bOK;
}

TShutdownMode CKernel::Run(void)
{
	m_Logger.Write(s_LogFrom, LogNotice,
		       "tiny386 circle: starting emulation "
		       "(%ldMB RAM, %dx%d)",
		       m_Config.mem_size / (1024 * 1024),
		       m_Config.width, m_Config.height);

	m_pPC->boot_start_time = get_uticks();

	/* DEBUG: verify Update() path using emulator framebuffer */
	if (m_pDisplay && m_pFramebuffer) {
		int w = GetEmuWidth();
		int h = GetEmuHeight();
		u32 *fb = (u32 *)m_pFramebuffer;
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				u32 r = (x * 255) / (w ? w : 1);
				u32 g = (y * 255) / (h ? h : 1);
				u32 b = 0x40;
				fb[y * w + x] = 0xFF000000 | (r << 16) | (g << 8) | b;
			}
		}
		m_pDisplay->Update(m_pFramebuffer, w, h);
	}

	/* main emulation loop (same as raspi/main.c:269) */
	while (m_pPC->shutdown_state != 8) {
		pc_step(m_pPC);
		/* DEBUG: force periodic VGA refresh even if vga_step says no */
		static unsigned s_FrameCounter = 0;
		if ((++s_FrameCounter % 2000) == 0) {
			vga_refresh(m_pPC->vga, redraw, this, 1);
		}
	}

	m_Logger.Write(s_LogFrom, LogNotice,
		       "tiny386 circle: emulation stopped");

	return ShutdownHalt;
}
