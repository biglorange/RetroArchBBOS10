#ifdef NDEBUG
#undef NDEBUG
#endif
#include <boolean.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "verbosity.h"
#include "input/input_keymaps.h"
#include "input/input_keyboard.h"
#include "runloop.h"
#include <screen/screen.h>
#include <bps/event.h>

static int mock_touch_id;
static int mock_pos[2];
static int mock_disp[2];
static int mock_buttons;
static int g_key_events[64];
static int g_key_count;
static int g_runloop_shutdown_calls;
static int g_nav_window_state;
struct mock_bps_event { int code; };
static struct mock_bps_event g_nav_event;
static struct mock_bps_event g_pause_event;
static int g_pause_event_ready;

#define main qnx_input_unused_main
#include "input/drivers/qnx_input.c"
#undef main

static struct qnx_input g_qnx;
screen_context_t screen_ctx;

int screen_get_event_property_iv(screen_event_t e, int p, int *v)
{
   (void)e;
   switch (p) {
      case SCREEN_PROPERTY_TOUCH_ID: *v = mock_touch_id; break;
      case SCREEN_PROPERTY_SOURCE_POSITION: v[0]=mock_pos[0]; v[1]=mock_pos[1]; break;
      case SCREEN_PROPERTY_DISPLACEMENT: v[0]=mock_disp[0]; v[1]=mock_disp[1]; break;
      case SCREEN_PROPERTY_BUTTONS: *v = mock_buttons; break;
      default: *v = 0; break;
   }
   return 0;
}
int screen_get_event_property_pv(screen_event_t e, int p, void **v) { (void)e;(void)p; *v=NULL; return 0; }
int screen_get_event_property_cv(screen_event_t e, int p, int n, char *v) { (void)e;(void)p; if(n>0)v[0]=0; return 0; }
int screen_get_context_property_iv(screen_context_t c, int p, int *v) { (void)c;(void)p; *v=0; return 0; }
int screen_get_context_property_pv(screen_context_t c, int p, void **v) { (void)c;(void)p;(void)v; return 0; }
int screen_get_device_property_iv(screen_device_t d, int p, int *v) { (void)d;(void)p; *v=0; return 0; }
int screen_get_device_property_cv(screen_device_t d, int p, int n, char *v) { (void)d;(void)p; if(n>0)v[0]=0; return 0; }
int screen_get_domain(void) { return 1; }

static settings_t g_settings;
settings_t *config_get_ptr(void) { return &g_settings; }
void input_keyboard_event(bool down, unsigned code, uint32_t character, uint16_t mod, unsigned device)
{
   (void)character; (void)mod; (void)device;
   if (g_key_count < 64) g_key_events[g_key_count++] = down ? (int)code : -(int)code;
}
void input_keymaps_init_keyboard_lut(const struct rarch_key_map *map) { (void)map; }
enum retro_key input_keymaps_translate_keysym_to_rk(unsigned sym) { return (enum retro_key)sym; }
unsigned input_keymaps_translate_rk_to_keysym(enum retro_key key) { return (unsigned)key; }
const struct rarch_key_map rarch_key_map_qnx[] = {{0, RETROK_UNKNOWN}};
const input_device_driver_t *input_joypad_init_driver(const char *ident, void *data) { (void)ident;(void)data; return NULL; }
bool input_joypad_pressed(const input_device_driver_t *driver, unsigned port, const void *binds, unsigned id) { (void)driver;(void)port;(void)binds;(void)id; return false; }
bool runloop_ctl(enum runloop_ctl_state state, void *data)
{
   (void)data;
   if (state == RUNLOOP_CTL_SET_SHUTDOWN)
      g_runloop_shutdown_calls++;
   return true;
}
bool video_driver_get_viewport_info(struct video_viewport *viewport)
{
   viewport->x = 0; viewport->y = 0; viewport->width = 100; viewport->height = 100;
   viewport->full_width = 100; viewport->full_height = 100;
   return true;
}
bool video_driver_translate_coord_viewport(void *vp, int mx, int my, int16_t *rx, int16_t *ry, int16_t *rsx, int16_t *rsy)
{
   (void)vp;
   if (rx) *rx=(int16_t)mx; if (ry) *ry=(int16_t)my;
   if (rsx) *rsx=(int16_t)mx; if (rsy) *rsy=(int16_t)my;
   return true;
}
void RARCH_LOG(const char *fmt, ...) { (void)fmt; }

int bps_get_event(bps_event_t **e, int timeout)
{
   (void)timeout;
   if (g_pause_event_ready) {
      g_pause_event_ready = 0;
      *e = &g_pause_event;
      return BPS_SUCCESS;
   }
   *e = NULL;
   return -1;
}
int bps_event_get_domain(bps_event_t *e) { (void)e; return 0; }
unsigned bps_event_get_code(bps_event_t *e) { return (unsigned)e->code; }
screen_event_t screen_event_get_event(bps_event_t *e) { (void)e; return NULL; }
int navigator_get_domain(void) { return 2; }
int navigator_event_get_window_state(bps_event_t *e) { (void)e; return g_nav_window_state; }
int navigator_event_get_syskey_key(bps_event_t *e) { (void)e; return 0; }
bool string_is_empty(const char *s) { return !s || !*s; }
bool input_autoconfigure_connect(const char *name, const char *display, const char *driver, unsigned port, unsigned vid, unsigned pid) { (void)name;(void)display;(void)driver;(void)port;(void)vid;(void)pid; return false; }
bool command_event(enum event_command cmd, void *data) { (void)cmd;(void)data; return true; }

static void reset_state(void)
{
   memset(&g_settings, 0, sizeof(g_settings));
   g_key_count = 0;
   memset(g_key_events, 0, sizeof(g_key_events));
   mock_disp[0] = mock_disp[1] = 0;
   mock_buttons = 0;
   g_runloop_shutdown_calls = 0;
   g_nav_window_state = 0;
   g_nav_event.code = 0;
   g_pause_event.code = 0;
   g_pause_event_ready = 0;
   memset(&g_qnx, 0, sizeof(g_qnx));
   for (int i = 0; i < MAX_TOUCH; ++i) {
      g_qnx.pointer[i].contact_id = -1;
      g_qnx.pointer[i].map = -1;
      g_qnx.touch_map[i] = -1;
   }
}

static void touch(int type, int id, int x, int y)
{
   mock_touch_id = id; mock_pos[0] = x; mock_pos[1] = y;
   qnx_process_touch_event(&g_qnx, NULL, type);
}

static void check_maps(void)
{
   unsigned i;
   for (i = 0; i < MAX_TOUCH; ++i) {
      int p = g_qnx.touch_map[i];
      if (i < g_qnx.pointer_count) {
         assert(p >= 0 && p < MAX_TOUCH);
         assert(g_qnx.pointer[p].contact_id >= 0);
         assert(g_qnx.pointer[p].map == (int)i);
      } else {
         assert(p == -1);
      }
   }
   for (i = 0; i < MAX_TOUCH; ++i) {
      if (g_qnx.pointer[i].contact_id >= 0)
         assert(g_qnx.pointer[i].map >= 0 && g_qnx.pointer[i].map < (int)g_qnx.pointer_count);
      else
         assert(g_qnx.pointer[i].map == -1);
   }
}

int main(void)
{
   int i;
   reset_state();
   {
      void *p = qnx_input_init();
      assert(p != NULL);
      free(p);
   }

   touch(SCREEN_EVENT_MTOUCH_TOUCH, 7, 10, 20);
   assert(g_qnx.pointer_count == 1);
   check_maps();
   touch(SCREEN_EVENT_MTOUCH_RELEASE, 7, 10, 20);
   assert(g_qnx.pointer_count == 0);
   check_maps();

   for (i = 0; i < MAX_TOUCH; ++i)
      touch(SCREEN_EVENT_MTOUCH_TOUCH, 100 + i, i, i);
   assert(g_qnx.pointer_count == MAX_TOUCH);
   check_maps();
   touch(SCREEN_EVENT_MTOUCH_RELEASE, 102, 0, 0);
   assert(g_qnx.pointer_count == MAX_TOUCH - 1);
   check_maps();
   touch(SCREEN_EVENT_MTOUCH_RELEASE, 100, 0, 0);
   assert(g_qnx.pointer_count == MAX_TOUCH - 2);
   check_maps();
   touch(SCREEN_EVENT_MTOUCH_RELEASE, 100, 0, 0);
   assert(g_qnx.pointer_count == MAX_TOUCH - 2);
   for (i = 0; i < MAX_TOUCH; ++i)
      touch(SCREEN_EVENT_MTOUCH_RELEASE, 100 + i, 0, 0);
   assert(g_qnx.pointer_count == 0);
   check_maps();

   for (i = 0; i < MAX_TOUCH; ++i)
      touch(SCREEN_EVENT_MTOUCH_TOUCH, 200 + i, i, i);
   touch(SCREEN_EVENT_MTOUCH_TOUCH, 999, 0, 0);
   assert(g_qnx.pointer_count == MAX_TOUCH);
   check_maps();
   for (i = 0; i < MAX_TOUCH; ++i)
      touch(SCREEN_EVENT_MTOUCH_RELEASE, 200 + i, 0, 0);
   assert(g_qnx.pointer_count == 0);

   reset_state();
   mock_disp[0] = -(TRACKPAD_THRESHOLD + 1); mock_disp[1] = 0;
   qnx_process_joystick_event(&g_qnx, NULL, 0);
   assert(g_key_count == 3 && g_key_events[0] == RETROK_LEFT && g_key_events[1] == -RETROK_LEFT && g_key_events[2] == -RETROK_RETURN);
   reset_state();
   mock_disp[0] = TRACKPAD_THRESHOLD + 1; mock_disp[1] = 0;
   qnx_process_joystick_event(&g_qnx, NULL, 0);
   assert(g_key_count == 3 && g_key_events[0] == RETROK_RIGHT && g_key_events[1] == -RETROK_RIGHT && g_key_events[2] == -RETROK_RETURN);
   reset_state();
   mock_disp[0] = 0; mock_disp[1] = -(TRACKPAD_THRESHOLD + 1);
   qnx_process_joystick_event(&g_qnx, NULL, 0);
   assert(g_key_count == 3 && g_key_events[0] == RETROK_UP && g_key_events[1] == -RETROK_UP && g_key_events[2] == -RETROK_RETURN);
   reset_state();
   mock_disp[0] = 0; mock_disp[1] = TRACKPAD_THRESHOLD + 1;
   qnx_process_joystick_event(&g_qnx, NULL, 0);
   assert(g_key_count == 3 && g_key_events[0] == RETROK_DOWN && g_key_events[1] == -RETROK_DOWN && g_key_events[2] == -RETROK_RETURN);
   reset_state();
   qnx_process_joystick_event(&g_qnx, NULL, 0);
   assert(g_key_count == 1 && g_key_events[0] == -RETROK_RETURN);

   /* Real Navigator exit events must still shut the application down.  Driver
    * reinitialization is covered in test_qnx_ctx.c and must never produce a
    * window-close/NAVIGATOR_EXIT event. */
   reset_state();
   g_nav_event.code = NAVIGATOR_WINDOW_STATE;
   g_nav_window_state = NAVIGATOR_WINDOW_FULLSCREEN;
   qnx_handle_navigator_event(&g_qnx, &g_nav_event);
   assert(g_runloop_shutdown_calls == 0);
   g_nav_event.code = NAVIGATOR_EXIT;
   qnx_handle_navigator_event(&g_qnx, &g_nav_event);
   assert(g_runloop_shutdown_calls == 1);

   /* Nested pause (THUMBNAIL/INVISIBLE) loop must also honor a real
    * NAVIGATOR_EXIT queued as the next BPS event. */
   reset_state();
   g_nav_event.code = NAVIGATOR_WINDOW_STATE;
   g_nav_window_state = NAVIGATOR_WINDOW_THUMBNAIL;
   g_pause_event.code = NAVIGATOR_EXIT;
   g_pause_event_ready = 1;
   qnx_handle_navigator_event(&g_qnx, &g_nav_event);
   assert(g_runloop_shutdown_calls == 1);

   puts("QNX_INPUT_REGRESSION_PASS");
   return 0;
}
