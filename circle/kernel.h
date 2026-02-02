#ifndef CIRCLE_KERNEL_H
#define CIRCLE_KERNEL_H

#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/screen.h>
#include <circle/serial.h>
#include <circle/exceptionhandler.h>
#include <circle/interrupt.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/usb/dwhcidevice.h>
#include <SDCard/emmc.h>
#include <fatfs/ff.h>
#include <circle/types.h>

#include "display.h"
#include "input.h"

extern "C" {
#include "pc.h"
#include "osd/osd.h"
}

enum TShutdownMode
{
	ShutdownNone,
	ShutdownHalt,
	ShutdownReboot
};

class CKernel
{
public:
	CKernel(void);
	~CKernel(void);

	boolean Initialize(void);
	TShutdownMode Run(void);

	/* accessors for static callbacks */
	CircleDisplay *GetDisplay(void) { return m_pDisplay; }
	u8 *GetFramebuffer(void) { return m_pFramebuffer; }
	PC *GetPC(void) { return m_pPC; }
	OSD *GetOSD(void) { return m_pOSD; }
	int IsOSDEnabled(void) const { return m_nOSDEnabled; }
	void ToggleOSD(void);

	int GetEmuWidth(void) const { return m_Config.width; }
	int GetEmuHeight(void) const { return m_Config.height; }

	/* key state tracking for OSD hotkeys */
	u8 *GetKeyState(void) { return m_KeyState; }

	/* USB plug-and-play update (called from poll callback) */
	void UpdateUSB(void);

	static CKernel *Get(void) { return s_pThis; }

private:
	boolean MountFileSystem(void);
	boolean ParseConfig(void);
	void ShowError(const char *msg, int code);

	/* Circle system objects (must be in this order) */
	CActLED			m_ActLED;
	CKernelOptions		m_Options;
	CDeviceNameService	m_DeviceNameService;
	CScreenDevice		m_Screen;
	CSerialDevice		m_Serial;
	CExceptionHandler	m_ExceptionHandler;
	CInterruptSystem	m_Interrupt;
	CTimer			m_Timer;
	CLogger			m_Logger;

	/* USB host controller (DWC for Pi Zero/1) */
	CDWHCIDevice		m_DWHCI;

	/* SD card and filesystem */
	CEMMCDevice		m_EMMC;
	FATFS			m_FatFs;

	/* Application state */
	CircleDisplay		*m_pDisplay;
	CircleInput		*m_pInput;

	PC			*m_pPC;
	PCConfig		m_Config;
	OSD			*m_pOSD;
	int			m_nOSDEnabled;
	u8			*m_pFramebuffer;

	/* key state for hotkey detection */
	u8			m_KeyState[128];

	static CKernel *s_pThis;
};

#endif /* CIRCLE_KERNEL_H */
