/*
 * input_probe: one-shot libretro diagnostic core for BB10/QNX.
 *
 * It records, separately:
 *   KBCB   - RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK events
 *   KBPOLL - RETRO_DEVICE_KEYBOARD polling for RETROK_* keycodes
 *   PAD    - RETRO_DEVICE_JOYPAD polling for IDs 0..15
 *
 * Output: <save directory>/input_probe.csv, only on state changes.
 *
 * The probe's per-core config maps Start to QNX RIGHT_SHIFT (0xE2 -> 226)
 * and Select to RETURN (0x0D -> 13), so one scan can verify both.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libretro.h"

#define PROBE_W 320
#define PROBE_H 320
#define PROBE_FPS 60
#define PROBE_RATE 44100
#define PROBE_FRAMES (PROBE_RATE / PROBE_FPS)

static retro_environment_t env_cb;
static retro_input_poll_t poll_cb;
static retro_input_state_t state_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_cb;
static FILE *logf;
static unsigned frame_no;
static unsigned char key_prev[RETROK_LAST];
static unsigned char pad_prev[16];


static void key_cb(bool down, unsigned keycode, uint32_t character,
                   uint16_t mod)
{
    if (!logf)
        return;
    fprintf(logf, "%u,KBCB,%u,%d,%u,%u\n", frame_no, keycode,
            down ? 1 : 0, (unsigned)character, (unsigned)mod);
    fflush(logf);
}

static int key_down(unsigned code)
{
    return state_cb ? state_cb(0, RETRO_DEVICE_KEYBOARD, 0, code) : 0;
}

static int pad_down(unsigned id)
{
    return state_cb ? state_cb(0, RETRO_DEVICE_JOYPAD, 0, id) : 0;
}

void retro_set_environment(retro_environment_t cb)
{
    bool no_game = true;
    struct retro_keyboard_callback kb;

    env_cb = cb;
    if (!cb)
        return;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_game);
    kb.callback = key_cb;
    cb(RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK, &kb);
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { state_cb = cb; }

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->library_name = "Input Probe";
    info->library_version = "1";
    info->valid_extensions = "probe";
    info->need_fullpath = false;
    info->block_extract = false;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = PROBE_W;
    info->geometry.base_height = PROBE_H;
    info->geometry.max_width = PROBE_W;
    info->geometry.max_height = PROBE_H;
    info->geometry.aspect_ratio = 1.0f;
    info->timing.fps = PROBE_FPS;
    info->timing.sample_rate = PROBE_RATE;
}

void retro_init(void)
{
    const char *dir = NULL;
    char path[2048];

    if (env_cb && env_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &dir) &&
        dir && dir[0]) {
        snprintf(path, sizeof(path), "%s/input_probe.csv", dir);
    } else {
        snprintf(path, sizeof(path), "input_probe.csv");
    }

    logf = fopen(path, "w");
    if (logf) {
        fprintf(logf, "frame,source,id,value,char,mod\n");
        fflush(logf);
    }
}

void retro_deinit(void)
{
    if (logf) {
        fclose(logf);
        logf = NULL;
    }
}

void retro_set_controller_port_device(unsigned port, unsigned device)
{
    (void)port;
    (void)device;
}

void retro_reset(void) {}

void retro_run(void)
{
    static uint16_t framebuf[PROBE_W * PROBE_H];
    static int16_t audiobuf[PROBE_FRAMES * 2];
    unsigned i;

    if (poll_cb)
        poll_cb();

    if (logf) {
        /* Keyboard polling and callback are distinct observations. */
        for (i = 0; i < RETROK_LAST; i++) {
            int down = key_down(i) ? 1 : 0;
            if (down != key_prev[i]) {
                key_prev[i] = (unsigned char)down;
                fprintf(logf, "%u,KBPOLL,%u,%d,0,0\n", frame_no, i, down);
                fflush(logf);
            }
        }
        for (i = 0; i < 16; i++) {
            int down = pad_down(i) ? 1 : 0;
            if (down != pad_prev[i]) {
                pad_prev[i] = (unsigned char)down;
                fprintf(logf, "%u,PAD,%u,%d,0,0\n", frame_no, i, down);
                fflush(logf);
            }
        }
    }

    if (video_cb)
        video_cb(framebuf, PROBE_W, PROBE_H, PROBE_W * sizeof(uint16_t));
    if (audio_cb)
        audio_cb(audiobuf, PROBE_FRAMES);

    frame_no++;
}

bool retro_load_game(const struct retro_game_info *info)
{
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_RGB565;
    (void)info;
    if (env_cb)
        (void)env_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info,
                             size_t num_info)
{
    (void)type; (void)info; (void)num_info;
    return false;
}

void retro_unload_game(void) {}
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *data, size_t size) { (void)data; (void)size; return false; }
bool retro_unserialize(const void *data, size_t size) { (void)data; (void)size; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    (void)index; (void)enabled; (void)code;
}
