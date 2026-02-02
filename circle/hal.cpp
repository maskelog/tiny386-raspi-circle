/*
 * tiny386 Circle port - Platform HAL functions
 *
 * Provides the hardware abstraction layer required by pc.h:
 *   get_uticks()  - monotonic microsecond timer
 *   bigmalloc()   - large memory allocation
 *   load_rom()    - load file into physical memory
 *
 * Also provides POSIX stubs needed by the emulator core
 * (usleep, clock_gettime) when newlib doesn't cover them.
 */

#include <circle/timer.h>
#include <circle/logger.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

extern "C" {

#include "pc.h"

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

/*
 * clock_gettime - POSIX clock shim for bare metal
 *
 * i386.c's get_nticks() calls clock_gettime(CLOCK_MONOTONIC, &ts).
 * Circle doesn't provide POSIX clocks, so we implement it using
 * CTimer::GetClockTicks() which returns microseconds.
 */
int clock_gettime(int clk_id, struct timespec *tp)
{
	(void)clk_id;
	unsigned long long ticks = CTimer::GetClockTicks();
	tp->tv_sec = (time_t)(ticks / 1000000ULL);
	tp->tv_nsec = (long)((ticks % 1000000ULL) * 1000ULL);
	return 0;
}

/*
 * usleep - suspend execution for microseconds
 *
 * Used by i386.c:cpui386_step() for HLT instruction timing.
 * Circle's CTimer::SimpleusDelay() busy-waits on the ARM timer.
 */
int usleep(unsigned usec)
{
	CTimer::SimpleusDelay(usec);
	return 0;
}

/*
 * get_uticks - monotonic microsecond timer
 *
 * Circle's CTimer::GetClockTicks() reads the ARM system timer
 * which counts in microseconds. This is the same unit as
 * raspi/main.c's clock_gettime(CLOCK_MONOTONIC) implementation.
 */
uint32_t get_uticks(void)
{
	return (uint32_t)CTimer::GetClockTicks();
}

/*
 * bigmalloc - allocate large memory blocks
 *
 * Used for emulator RAM (32MB default) and VGA memory (4MB).
 * Circle's newlib provides standard malloc() from the heap.
 * Pi Zero has 512MB, plenty for the emulator.
 */
void *bigmalloc(size_t size)
{
	void *p = malloc(size);
	if (!p) {
		CLogger::Get()->Write("hal", LogPanic,
				      "bigmalloc: failed to allocate %u bytes",
				      (unsigned)size);
	}
	return p;
}

/*
 * load_rom - load a ROM/BIOS file into emulator physical memory
 *
 * Identical logic to raspi/main.c:46-64.
 * Uses standard fopen/fread which work through Circle's newlib
 * stdio integration (STDLIB_SUPPORT=3) with the FAT filesystem.
 */
int load_rom(void *phys_mem, const char *file, uword addr, int backward)
{
	FILE *fp = fopen_with_root_fallback(file, "rb");
	if (fp == NULL) {
		CLogger::Get()->Write("hal", LogError,
				      "load_rom: open %s failed", file);
		return -1;
	}

	fseek(fp, 0, SEEK_END);
	int len = ftell(fp);
	CLogger::Get()->Write("hal", LogNotice,
			      "load_rom: %s, len %d", file, len);
	rewind(fp);

	if (backward)
		fread((char *)phys_mem + addr - len, 1, len, fp);
	else
		fread((char *)phys_mem + addr, 1, len, fp);
	fclose(fp);
	return len;
}

} /* extern "C" */
