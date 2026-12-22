#include <boolean.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include "verbosity.h"
#include "configuration.h"
#include <sys/asoundlib.h>

static int g_fail_step;
static int g_open, g_nonblock, g_info, g_params, g_setup, g_prepare, g_close;
static snd_pcm_t *g_pcm;
static settings_t g_settings;

#define main alsa_qsa_unused_main
#include "audio/drivers/alsa_qsa.c"
#undef main

settings_t *config_get_ptr(void) { return &g_settings; }
void RARCH_LOG(const char *fmt, ...) { (void)fmt; }
void RARCH_ERR(const char *fmt, ...) { (void)fmt; }
static void reset_all(void)
{
   g_fail_step = 0; g_open = g_nonblock = g_info = g_params = g_setup = g_prepare = g_close = 0;
   g_pcm = malloc(16); memset(g_pcm, 0, 16);
   memset(&g_settings, 0, sizeof(g_settings));
}
int snd_pcm_open_preferred(snd_pcm_t **pcm, int *card, int *dev, int mode) { (void)mode; g_open++; if (g_fail_step==1) return -1; *pcm=g_pcm; *card=0; *dev=0; return 0; }
int snd_pcm_nonblock_mode(snd_pcm_t *pcm, int on) { (void)pcm;(void)on; g_nonblock++; return g_fail_step==2 ? -1 : 0; }
int snd_pcm_channel_info(snd_pcm_t *pcm, snd_pcm_channel_info_t *pi) { (void)pcm; pi->max_fragment_size=1024; g_info++; return g_fail_step==3 ? -1 : 0; }
int snd_pcm_channel_params(snd_pcm_t *pcm, snd_pcm_channel_params_t *p) { (void)pcm;(void)p; g_params++; return g_fail_step==4 ? -1 : 0; }
int snd_pcm_channel_setup(snd_pcm_t *pcm, snd_pcm_channel_setup_t *s) { (void)pcm;(void)s; g_setup++; return g_fail_step==5 ? -1 : 0; }
int snd_pcm_channel_prepare(snd_pcm_t *pcm, int ch) { (void)pcm;(void)ch; g_prepare++; return g_fail_step==6 ? -1 : 0; }
int snd_pcm_close(snd_pcm_t *pcm) { assert(pcm==g_pcm); g_close++; return 0; }
int snd_pcm_channel_status(snd_pcm_t *pcm, snd_pcm_channel_status_t *s) { (void)pcm; s->status=0; return 0; }
int snd_pcm_write(snd_pcm_t *pcm, const void *buf, size_t n) { (void)pcm;(void)buf; return (int)n; }
const char *snd_strerror(int err) { (void)err; return "mock"; }
int snd_pcm_playback_pause(snd_pcm_t *pcm) { (void)pcm; return 0; }
int snd_pcm_playback_resume(snd_pcm_t *pcm) { (void)pcm; return 0; }

int main(void)
{
   unsigned new_rate;
   void *h;
   int step;
   for (step = 0; step <= 6; ++step) {
      reset_all();
      g_fail_step = step;
      new_rate = 0;
      h = alsa_qsa_init(NULL, 48000, 64, &new_rate);
      if (step == 0) {
         assert(h != NULL);
         assert(new_rate == 48000);
         alsa_qsa_free(h);
         assert(g_close == 1);
      } else {
         assert(h == NULL);
         assert(g_close == (step >= 2 ? 1 : 0)); /* step 1 fails before pcm assigned */
      }
      free(g_pcm);
   }
   puts("ALSA_QSA_REGRESSION_PASS");
   return 0;
}
