/*
 * tiny386 Circle port - newlib syscall stubs
 *
 * Bridges newlib's low-level syscalls to Circle's bare metal APIs:
 *   _sbrk  -> Circle's CMemorySystem heap
 *   _open/_close/_read/_write/_lseek/_fstat -> ChaN's FatFs
 *   _exit  -> Circle's halt()
 *   _gettimeofday -> CTimer::GetClockTicks()
 *
 * This replaces circle-stdlib for our specific needs.
 */

#include <circle/memory.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include <sys/stat.h>
#include <sys/types.h>
#include <sys/time.h>
#include <errno.h>
#include <string.h>
#include <reent.h>
#include <cstdio>

/* File descriptor table: fd 0-2 are console, 3+ map to FatFs files */
#define FD_OFFSET	3
#define MAX_FILES	16

static FIL s_Files[MAX_FILES];
static int s_FileUsed[MAX_FILES];

/* Newlib heap: allocated from Circle's heap on first use */
#define NEWLIB_HEAP_SIZE	(64 * 1024 * 1024)

extern "C" {

/* ---- Heap management ---- */

void *_sbrk(int incr)
{
	static char *s_pBrk = 0;
	static char *s_pEnd = 0;

	if (!s_pBrk) {
		s_pBrk = (char *)CMemorySystem::HeapAllocate(
			NEWLIB_HEAP_SIZE, HEAP_LOW);
		if (!s_pBrk) {
			errno = ENOMEM;
			return (void *)-1;
		}
		s_pEnd = s_pBrk + NEWLIB_HEAP_SIZE;
	}

	if (s_pBrk + incr > s_pEnd) {
		errno = ENOMEM;
		return (void *)-1;
	}

	char *prev = s_pBrk;
	s_pBrk += incr;
	return prev;
}

/* ---- File I/O via ChaN's FatFs ---- */

/*
 * Map a path to FatFs format. FatFs expects "SD:/path" or just "/path"
 * when a default drive is set. We prepend "SD:" if not present.
 */
static const char *fatfs_path(const char *path, char *buf, int bufsize)
{
	if (path[0] == '/' || strncmp(path, "SD:", 3) == 0)
	{
		/* Prepend "SD:" for absolute paths */
		if (path[0] == '/') {
			snprintf(buf, bufsize, "SD:%s", path);
			return buf;
		}
		return path;
	}
	/* Relative path - prepend "SD:/" */
	snprintf(buf, bufsize, "SD:/%s", path);
	return buf;
}

int _open(const char *name, int flags, int mode)
{
	(void)mode;
	int slot = -1;
	for (int i = 0; i < MAX_FILES; i++) {
		if (!s_FileUsed[i]) { slot = i; break; }
	}
	if (slot < 0) { errno = ENFILE; return -1; }

	BYTE ff_mode = 0;
	int accmode = flags & 3;
	if (accmode == 0)      ff_mode = FA_READ;
	else if (accmode == 1) ff_mode = FA_WRITE;
	else                   ff_mode = FA_READ | FA_WRITE;

	if (flags & 0x0200) ff_mode |= FA_CREATE_ALWAYS; /* O_CREAT|O_TRUNC */
	else                ff_mode |= FA_OPEN_EXISTING;

	char buf[256];
	FRESULT res = f_open(&s_Files[slot], fatfs_path(name, buf, sizeof(buf)),
			     ff_mode);
	if (res != FR_OK) {
		errno = (res == FR_NO_FILE || res == FR_NO_PATH) ? ENOENT : EIO;
		return -1;
	}

	s_FileUsed[slot] = 1;
	return slot + FD_OFFSET;
}

int _close(int fd)
{
	if (fd < FD_OFFSET) return 0;
	int slot = fd - FD_OFFSET;
	if (slot < 0 || slot >= MAX_FILES || !s_FileUsed[slot]) {
		errno = EBADF;
		return -1;
	}
	f_close(&s_Files[slot]);
	s_FileUsed[slot] = 0;
	return 0;
}

int _read(int fd, char *buf, int len)
{
	if (fd < FD_OFFSET) return 0;
	int slot = fd - FD_OFFSET;
	if (slot < 0 || slot >= MAX_FILES || !s_FileUsed[slot]) {
		errno = EBADF;
		return -1;
	}
	UINT br;
	FRESULT res = f_read(&s_Files[slot], buf, len, &br);
	if (res != FR_OK) { errno = EIO; return -1; }
	return (int)br;
}

int _write(int fd, const char *buf, int len)
{
	/* stdout/stderr: discard (emulator debug output) */
	if (fd == 1 || fd == 2) return len;
	if (fd < FD_OFFSET) return len;

	int slot = fd - FD_OFFSET;
	if (slot < 0 || slot >= MAX_FILES || !s_FileUsed[slot]) {
		errno = EBADF;
		return -1;
	}
	UINT bw;
	FRESULT res = f_write(&s_Files[slot], buf, len, &bw);
	if (res != FR_OK) { errno = EIO; return -1; }
	return (int)bw;
}

int _lseek(int fd, int offset, int whence)
{
	if (fd < FD_OFFSET) return 0;
	int slot = fd - FD_OFFSET;
	if (slot < 0 || slot >= MAX_FILES || !s_FileUsed[slot]) {
		errno = EBADF;
		return -1;
	}

	FSIZE_t pos;
	switch (whence) {
	case 0: pos = (FSIZE_t)offset; break;
	case 1: pos = f_tell(&s_Files[slot]) + offset; break;
	case 2: pos = f_size(&s_Files[slot]) + offset; break;
	default: errno = EINVAL; return -1;
	}

	FRESULT res = f_lseek(&s_Files[slot], pos);
	if (res != FR_OK) { errno = EIO; return -1; }
	return (int)f_tell(&s_Files[slot]);
}

int _fstat(int fd, struct stat *st)
{
	memset(st, 0, sizeof(*st));
	if (fd < FD_OFFSET) {
		st->st_mode = S_IFCHR;
		return 0;
	}
	int slot = fd - FD_OFFSET;
	if (slot < 0 || slot >= MAX_FILES || !s_FileUsed[slot]) {
		errno = EBADF;
		return -1;
	}
	st->st_mode = S_IFREG;
	st->st_size = f_size(&s_Files[slot]);
	return 0;
}

int _isatty(int fd)
{
	return (fd < FD_OFFSET) ? 1 : 0;
}

/* ---- Process stubs ---- */

void _exit(int status)
{
	(void)status;
	extern void halt(void);
	halt();
	while (1) {}
}

int _kill(int pid, int sig)
{
	(void)pid; (void)sig;
	errno = EINVAL;
	return -1;
}

int _getpid(void)
{
	return 1;
}

/* ---- Time ---- */

int _gettimeofday(struct timeval *tv, void *tz)
{
	(void)tz;
	if (tv) {
		unsigned long long ticks = CTimer::GetClockTicks();
		tv->tv_sec = ticks / 1000000ULL;
		tv->tv_usec = ticks % 1000000ULL;
	}
	return 0;
}

/* ---- Misc stubs ---- */

void _fini(void)
{
}

/*
 * setlinebuf - BSD function used by i386.c
 * Map to setvbuf with line buffering.
 */
void setlinebuf(void *fp)
{
	/* In bare metal, stderr has no real backing; just ignore */
	(void)fp;
}

} /* extern "C" */
