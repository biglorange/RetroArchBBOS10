#ifndef MOCK_ASOUNDLIB_H
#define MOCK_ASOUNDLIB_H
#include <stddef.h>
typedef struct mock_pcm snd_pcm_t;
typedef long snd_pcm_sframes_t;
typedef struct { int channel; int max_fragment_size; } snd_pcm_channel_info_t;
typedef struct {
   int channel; int mode;
   struct { int interleave; int format; unsigned rate; int voices; } format;
   int start_mode, stop_mode;
   struct { struct { int frag_size, frags_min, frags_max; } block; } buf;
} snd_pcm_channel_params_t;
typedef struct { int channel; } snd_pcm_channel_setup_t;
typedef struct { int channel; int status; } snd_pcm_channel_status_t;
#define SND_PCM_OPEN_PLAYBACK 1
#define SND_PCM_CHANNEL_PLAYBACK 2
#define SND_PCM_MODE_BLOCK 3
#define SND_PCM_SFMT_S16_LE 4
#define SND_PCM_START_FULL 5
#define SND_PCM_STOP_STOP 6
#define SND_PCM_STATUS_UNSECURE 7
#define SND_PCM_STATUS_UNDERRUN 8
#define SND_PCM_STATUS_OVERRUN 9
#define SND_PCM_STATUS_CHANGE 10
#define SND_PCM_STATUS_ERROR 11
#define SND_PCM_STATUS_SUSPENDED 12
#define EOK 0
#define EPROTO 71
int snd_pcm_open_preferred(snd_pcm_t **pcm, int *card, int *dev, int mode);
int snd_pcm_nonblock_mode(snd_pcm_t *pcm, int on);
int snd_pcm_channel_info(snd_pcm_t *pcm, snd_pcm_channel_info_t *pi);
int snd_pcm_channel_params(snd_pcm_t *pcm, snd_pcm_channel_params_t *params);
int snd_pcm_channel_setup(snd_pcm_t *pcm, snd_pcm_channel_setup_t *setup);
int snd_pcm_channel_prepare(snd_pcm_t *pcm, int channel);
int snd_pcm_channel_status(snd_pcm_t *pcm, snd_pcm_channel_status_t *status);
int snd_pcm_close(snd_pcm_t *pcm);
const char *snd_strerror(int err);
int snd_pcm_write(snd_pcm_t *pcm, const void *buf, size_t n);
int snd_pcm_playback_pause(snd_pcm_t *pcm);
int snd_pcm_playback_resume(snd_pcm_t *pcm);
#endif
