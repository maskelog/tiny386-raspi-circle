/*
 * tiny386 Circle port - main entry point
 *
 * Circle's sysinit calls main() after hardware initialization.
 * We create the CKernel object and run the emulation loop.
 */

#include "kernel.h"
#include <circle/startup.h>

int main(void)
{
	CKernel Kernel;
	if (!Kernel.Initialize()) {
		halt();
		return EXIT_HALT;
	}

	TShutdownMode ShutdownMode = Kernel.Run();

	switch (ShutdownMode) {
	case ShutdownReboot:
		reboot();
		return EXIT_REBOOT;
	case ShutdownHalt:
	default:
		halt();
		return EXIT_HALT;
	}
}
