#include "fb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>

struct RaspiFB {
	int fd;
	uint8_t *mem;
	size_t mem_size;

	/* physical screen info */
	int scr_width;
	int scr_height;
	int scr_bpp;		/* bits per pixel */
	int scr_stride;

	/* emulator output dimensions */
	int emu_width;
	int emu_height;

	/* offset to center the emulator output */
	int off_x;
	int off_y;
};

RaspiFB *raspifb_init(int emu_width, int emu_height)
{
	RaspiFB *fb = calloc(1, sizeof(RaspiFB));
	if (!fb)
		return NULL;

	fb->fd = open("/dev/fb0", O_RDWR);
	if (fb->fd < 0) {
		perror("raspifb: open /dev/fb0");
		free(fb);
		return NULL;
	}

	struct fb_var_screeninfo vinfo;
	if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &vinfo) < 0) {
		perror("raspifb: FBIOGET_VSCREENINFO");
		close(fb->fd);
		free(fb);
		return NULL;
	}

	fb->scr_width = vinfo.xres;
	fb->scr_height = vinfo.yres;
	fb->scr_bpp = vinfo.bits_per_pixel;

	struct fb_fix_screeninfo finfo;
	if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
		perror("raspifb: FBIOGET_FSCREENINFO");
		close(fb->fd);
		free(fb);
		return NULL;
	}

	fb->scr_stride = finfo.line_length;
	fb->mem_size = finfo.smem_len;
	fb->emu_width = emu_width;
	fb->emu_height = emu_height;

	/* center the emulator output on screen */
	fb->off_x = 0;
	fb->off_y = 0;
	if (fb->scr_width > emu_width)
		fb->off_x = (fb->scr_width - emu_width) / 2;
	if (fb->scr_height > emu_height)
		fb->off_y = (fb->scr_height - emu_height) / 2;

	fb->mem = mmap(NULL, fb->mem_size, PROT_READ | PROT_WRITE,
		       MAP_SHARED, fb->fd, 0);
	if (fb->mem == MAP_FAILED) {
		perror("raspifb: mmap");
		close(fb->fd);
		free(fb);
		return NULL;
	}

	/* clear screen to black */
	memset(fb->mem, 0, fb->mem_size);

	fprintf(stderr, "raspifb: %dx%d %dbpp stride=%d emu=%dx%d offset=(%d,%d)\n",
		fb->scr_width, fb->scr_height, fb->scr_bpp, fb->scr_stride,
		emu_width, emu_height, fb->off_x, fb->off_y);

	/* hide cursor */
	int tty_fd = open("/dev/tty0", O_RDWR);
	if (tty_fd >= 0) {
		write(tty_fd, "\033[?25l", 6);
		close(tty_fd);
	}

	return fb;
}

void raspifb_close(RaspiFB *fb)
{
	if (!fb)
		return;

	/* show cursor */
	int tty_fd = open("/dev/tty0", O_RDWR);
	if (tty_fd >= 0) {
		write(tty_fd, "\033[?25h", 6);
		close(tty_fd);
	}

	memset(fb->mem, 0, fb->mem_size);
	munmap(fb->mem, fb->mem_size);
	close(fb->fd);
	free(fb);
}

/*
 * Blit emulator framebuffer (32bpp BGRA) to screen.
 * Handles 16bpp and 32bpp screen modes.
 */
void raspifb_update(RaspiFB *fb, const uint8_t *src,
		    int src_w, int src_h)
{
	int copy_w = src_w;
	int copy_h = src_h;

	if (copy_w > fb->scr_width)
		copy_w = fb->scr_width;
	if (copy_h > fb->scr_height)
		copy_h = fb->scr_height;

	int scr_bpp_bytes = fb->scr_bpp / 8;

	if (fb->scr_bpp == 32) {
		/* 32bpp screen: direct copy with centering */
		for (int y = 0; y < copy_h; y++) {
			uint8_t *dst = fb->mem +
				(y + fb->off_y) * fb->scr_stride +
				fb->off_x * scr_bpp_bytes;
			const uint8_t *s = src + y * src_w * 4;
			memcpy(dst, s, copy_w * 4);
		}
	} else if (fb->scr_bpp == 16) {
		/* 16bpp screen: convert BGRA -> RGB565 */
		for (int y = 0; y < copy_h; y++) {
			uint16_t *dst = (uint16_t *)(fb->mem +
				(y + fb->off_y) * fb->scr_stride +
				fb->off_x * scr_bpp_bytes);
			const uint8_t *s = src + y * src_w * 4;
			for (int x = 0; x < copy_w; x++) {
				uint8_t b = s[0];
				uint8_t g = s[1];
				uint8_t r = s[2];
				dst[x] = ((r >> 3) << 11) |
					 ((g >> 2) << 5) |
					 (b >> 3);
				s += 4;
			}
		}
	}
}

int raspifb_get_width(RaspiFB *fb)
{
	return fb->scr_width;
}

int raspifb_get_height(RaspiFB *fb)
{
	return fb->scr_height;
}

int raspifb_get_bpp(RaspiFB *fb)
{
	return fb->scr_bpp;
}
