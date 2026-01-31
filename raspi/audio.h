#ifndef RASPI_AUDIO_H
#define RASPI_AUDIO_H

#include <stdint.h>

typedef struct RaspiAudio RaspiAudio;

typedef void (*raspi_audio_cb)(void *opaque, uint8_t *stream, int len);

RaspiAudio *raspi_audio_init(raspi_audio_cb callback, void *opaque);
void raspi_audio_close(RaspiAudio *audio);

#endif /* RASPI_AUDIO_H */
