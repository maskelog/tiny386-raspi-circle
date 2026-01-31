#include "audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <alsa/asoundlib.h>

#define SAMPLE_RATE	44100
#define CHANNELS	2
#define BUFFER_FRAMES	1024
#define PERIOD_FRAMES	512

struct RaspiAudio {
	snd_pcm_t *pcm;
	pthread_t thread;
	int running;

	raspi_audio_cb callback;
	void *opaque;
};

static void *audio_thread(void *arg)
{
	RaspiAudio *audio = arg;
	int buf_bytes = PERIOD_FRAMES * CHANNELS * 2;	/* S16_LE stereo */
	int16_t *buf = malloc(buf_bytes);

	while (audio->running) {
		memset(buf, 0, buf_bytes);
		if (audio->callback)
			audio->callback(audio->opaque,
					(uint8_t *) buf, buf_bytes);

		int16_t *ptr = buf;
		int frames_left = PERIOD_FRAMES;
		while (frames_left > 0) {
			int ret = snd_pcm_writei(audio->pcm, ptr, frames_left);
			if (ret < 0) {
				ret = snd_pcm_recover(audio->pcm, ret, 1);
				if (ret < 0) {
					fprintf(stderr,
						"raspi_audio: write failed: %s\n",
						snd_strerror(ret));
					break;
				}
				continue;
			}
			ptr += ret * CHANNELS;
			frames_left -= ret;
		}
	}

	free(buf);
	return NULL;
}

RaspiAudio *raspi_audio_init(raspi_audio_cb callback, void *opaque)
{
	RaspiAudio *audio = calloc(1, sizeof(RaspiAudio));
	if (!audio)
		return NULL;

	audio->callback = callback;
	audio->opaque = opaque;

	int err = snd_pcm_open(&audio->pcm, "default",
			       SND_PCM_STREAM_PLAYBACK, 0);
	if (err < 0) {
		fprintf(stderr, "raspi_audio: open failed: %s\n",
			snd_strerror(err));
		free(audio);
		return NULL;
	}

	snd_pcm_hw_params_t *hw_params;
	snd_pcm_hw_params_alloca(&hw_params);
	snd_pcm_hw_params_any(audio->pcm, hw_params);

	snd_pcm_hw_params_set_access(audio->pcm, hw_params,
				     SND_PCM_ACCESS_RW_INTERLEAVED);
	snd_pcm_hw_params_set_format(audio->pcm, hw_params,
				     SND_PCM_FORMAT_S16_LE);
	snd_pcm_hw_params_set_channels(audio->pcm, hw_params, CHANNELS);

	unsigned int rate = SAMPLE_RATE;
	snd_pcm_hw_params_set_rate_near(audio->pcm, hw_params, &rate, NULL);

	snd_pcm_uframes_t buffer_size = BUFFER_FRAMES;
	snd_pcm_hw_params_set_buffer_size_near(audio->pcm, hw_params,
					       &buffer_size);

	snd_pcm_uframes_t period_size = PERIOD_FRAMES;
	snd_pcm_hw_params_set_period_size_near(audio->pcm, hw_params,
					       &period_size, NULL);

	err = snd_pcm_hw_params(audio->pcm, hw_params);
	if (err < 0) {
		fprintf(stderr, "raspi_audio: hw_params failed: %s\n",
			snd_strerror(err));
		snd_pcm_close(audio->pcm);
		free(audio);
		return NULL;
	}

	err = snd_pcm_prepare(audio->pcm);
	if (err < 0) {
		fprintf(stderr, "raspi_audio: prepare failed: %s\n",
			snd_strerror(err));
		snd_pcm_close(audio->pcm);
		free(audio);
		return NULL;
	}

	fprintf(stderr, "raspi_audio: %u Hz, %d ch, S16_LE, "
		"buffer=%lu period=%lu\n",
		rate, CHANNELS, buffer_size, period_size);

	audio->running = 1;
	err = pthread_create(&audio->thread, NULL, audio_thread, audio);
	if (err) {
		fprintf(stderr, "raspi_audio: thread create failed\n");
		snd_pcm_close(audio->pcm);
		free(audio);
		return NULL;
	}

	return audio;
}

void raspi_audio_close(RaspiAudio *audio)
{
	if (!audio)
		return;

	audio->running = 0;
	pthread_join(audio->thread, NULL);
	snd_pcm_drain(audio->pcm);
	snd_pcm_close(audio->pcm);
	free(audio);
}
