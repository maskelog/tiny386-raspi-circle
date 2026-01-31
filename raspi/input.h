#ifndef RASPI_INPUT_H
#define RASPI_INPUT_H

#include <stdint.h>

typedef struct RaspiInput RaspiInput;

typedef void (*raspi_key_cb)(void *opaque, int keypress, int keycode);
typedef void (*raspi_mouse_cb)(void *opaque, int dx, int dy, int dz,
			       int buttons);

RaspiInput *raspi_input_init(raspi_key_cb key_cb, raspi_mouse_cb mouse_cb,
			     void *opaque);
void raspi_input_close(RaspiInput *inp);

/* poll for pending events (non-blocking) */
void raspi_input_poll(RaspiInput *inp);

#endif /* RASPI_INPUT_H */
