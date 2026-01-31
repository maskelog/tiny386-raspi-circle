#ifndef RASPI_FB_H
#define RASPI_FB_H

#include <stdint.h>

typedef struct RaspiFB RaspiFB;

RaspiFB *raspifb_init(int emu_width, int emu_height);
void raspifb_close(RaspiFB *fb);

/* blit emulator framebuffer to screen */
void raspifb_update(RaspiFB *fb, const uint8_t *src,
		    int src_w, int src_h);

/* get screen dimensions */
int raspifb_get_width(RaspiFB *fb);
int raspifb_get_height(RaspiFB *fb);
int raspifb_get_bpp(RaspiFB *fb);

#endif /* RASPI_FB_H */
