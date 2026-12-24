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
#include <EGL/egl.h>
#include <screen/screen.h>
#include <bps/screen.h>
#include <bps/navigator.h>

static int g_fail_step;
static int g_ctx_creates, g_ctx_destroys, g_win_creates, g_win_destroys;
static int g_winbuf_creates, g_ev_req, g_ev_stop, g_nav_req, g_nav_stop, g_nav_lock;
static int g_winprop_sets;
static bool g_win_buffers_created;
static int g_egl_init, g_egl_ctx, g_egl_surf, g_egl_destroy;
static int g_egl_destroy_calls;
static screen_context_t g_ctx_ret;
static screen_window_t g_win_ret;
static screen_display_t g_disp_ret;

#ifndef min
#define min(a,b) ((a)<(b)?(a):(b))
#endif
void frontend_driver_destroy_signal_handler_state(void);

#define main qnx_ctx_unused_main
#include "gfx/drivers_context/qnx_ctx.c"
#undef main

static void reset_counters(void)
{
   g_fail_step = 0;
   g_ctx_creates = g_ctx_destroys = g_win_creates = g_win_destroys = 0;
   g_winbuf_creates = g_ev_req = g_ev_stop = g_nav_req = g_nav_stop = g_nav_lock = 0;
   g_winprop_sets = 0;
   g_win_buffers_created = false;
   g_egl_init = g_egl_ctx = g_egl_surf = g_egl_destroy = 0;
   g_egl_destroy_calls = 0;
}
static void reset_counts(void)
{
   reset_counters();
   g_ctx_ret = malloc(16); g_win_ret = malloc(16); g_disp_ret = malloc(16);
   memset(g_ctx_ret, 0, 16); memset(g_win_ret, 0, 16); memset(g_disp_ret, 0, 16);
   screen_ctx = NULL; screen_win = NULL;
   screen_ctx_owned = screen_win_owned = false;
   screen_events_requested = navigator_events_requested = false;
}
static void free_handles(void)
{
   free(g_ctx_ret); free(g_win_ret); free(g_disp_ret);
   g_ctx_ret = NULL; g_win_ret = NULL; g_disp_ret = NULL;
}

int screen_create_context(screen_context_t *ctx, int flags) { (void)flags; g_ctx_creates++; if (g_fail_step==1) { *ctx=NULL; return -1; } *ctx = g_ctx_ret; return 0; }
int screen_destroy_context(screen_context_t ctx) { assert(ctx == g_ctx_ret); g_ctx_destroys++; return 0; }
int screen_create_window(screen_window_t *win, screen_context_t ctx) { assert(ctx == g_ctx_ret); g_win_creates++; if (g_fail_step==5) { *win=NULL; return -1; } *win = g_win_ret; return 0; }
int screen_destroy_window(screen_window_t win) { assert(win == g_win_ret); g_win_destroys++; g_win_buffers_created = false; return 0; }
int screen_set_window_property_iv(screen_window_t win, int p, const int *v) { (void)p;(void)v; assert(win==g_win_ret); g_winprop_sets++; if (g_win_buffers_created) return -1; return g_fail_step==10 ? -1 : 0; }
int screen_get_window_property_iv(screen_window_t win, int p, int *v) { (void)p;(void)win; if (v) { v[0]=1280; v[1]=720; } return 0; }
int screen_get_window_property_pv(screen_window_t win, int p, void **v) { (void)p;(void)win; *v = g_disp_ret; return 0; }
int screen_get_display_property_iv(screen_display_t d, int p, int *v) { (void)p;(void)d; if (v) { v[0]=1280; v[1]=720; } return 0; }
int screen_get_display_property_pv(screen_display_t d, int p, void **v) { (void)p;(void)d; *v = NULL; return 0; }
int screen_create_window_buffers(screen_window_t win, int count) { (void)count; assert(win==g_win_ret); g_winbuf_creates++; if (g_win_buffers_created) return -1; if (g_fail_step==9) return -1; g_win_buffers_created = true; return 0; }
int screen_get_event_property_iv(screen_event_t e, int p, int *v) { (void)e;(void)p; *v=0; return 0; }
int screen_get_event_property_pv(screen_event_t e, int p, void **v) { (void)e;(void)p; *v=NULL; return 0; }
int screen_get_context_property_iv(screen_context_t c, int p, int *v) { (void)c;(void)p; *v=0; return 0; }
int screen_get_context_property_pv(screen_context_t c, int p, void **v) { (void)c;(void)p;(void)v; return 0; }
int screen_get_device_property_iv(screen_device_t d, int p, int *v) { (void)d;(void)p; *v=0; return 0; }
int screen_get_device_property_cv(screen_device_t d, int p, int n, char *v) { (void)d;(void)p; if(n>0)v[0]=0; return 0; }
int screen_get_domain(void) { return 1; }
int screen_request_events(screen_context_t ctx) { assert(ctx==g_ctx_ret); g_ev_req++; return g_fail_step==2 ? -1 : BPS_SUCCESS; }
int screen_stop_events(screen_context_t ctx) { assert(ctx==g_ctx_ret); g_ev_stop++; return 0; }
int navigator_request_events(int flags) { (void)flags; g_nav_req++; return g_fail_step==3 ? -1 : BPS_SUCCESS; }
int navigator_stop_events(int flags) { (void)flags; g_nav_stop++; return 0; }
int navigator_rotation_lock(bool locked) { (void)locked; g_nav_lock++; return g_fail_step==4 ? -1 : BPS_SUCCESS; }
int navigator_get_domain(void) { return 2; }

EGLint eglGetError(void) { return 0; }
EGLDisplay eglGetDisplay(NativeDisplayType d) { (void)d; return (g_fail_step==6) ? EGL_NO_DISPLAY : (EGLDisplay)0x1000; }
EGLBoolean eglInitialize(EGLDisplay d, EGLint *maj, EGLint *min) { (void)d; *maj=1; *min=4; g_egl_init++; return 1; }
EGLBoolean eglChooseConfig(EGLDisplay d, const EGLint *a, EGLConfig *c, EGLint n, EGLint *out) { (void)d;(void)a;(void)c; *out=n; return 1; }
EGLContext eglCreateContext(EGLDisplay d, EGLConfig c, EGLContext s, const EGLint *a) { (void)d;(void)c;(void)s;(void)a; g_egl_ctx++; return g_fail_step==7 ? EGL_NO_CONTEXT : (EGLContext)0x2000; }
EGLSurface eglCreateWindowSurface(EGLDisplay d, EGLConfig c, NativeWindowType w, const EGLint *a) { (void)d;(void)c;(void)w;(void)a; g_egl_surf++; return g_fail_step==8 ? EGL_NO_SURFACE : (EGLSurface)0x3000; }
EGLBoolean eglMakeCurrent(EGLDisplay d, EGLSurface dr, EGLSurface rd, EGLContext c) { (void)d;(void)dr;(void)rd;(void)c; return 1; }
EGLBoolean eglDestroyContext(EGLDisplay d, EGLContext c) { (void)d;(void)c; return 1; }
EGLBoolean eglDestroySurface(EGLDisplay d, EGLSurface s) { (void)d;(void)s; return 1; }
EGLBoolean eglTerminate(EGLDisplay d) { (void)d; return 1; }
EGLBoolean eglSwapBuffers(EGLDisplay d, EGLSurface s) { (void)d;(void)s; return 1; }
EGLBoolean eglSwapInterval(EGLDisplay d, EGLint i) { (void)d;(void)i; return 1; }
EGLBoolean eglQuerySurface(EGLDisplay d, EGLSurface s, EGLint p, EGLint *v) { (void)d;(void)s;(void)p; *v=720; return 1; }
EGLContext eglGetCurrentContext(void) { return (EGLContext)0x2000; }
EGLBoolean eglGetConfigAttrib(EGLDisplay d, EGLConfig c, EGLint p, EGLint *v) { (void)d;(void)c;(void)p; *v=0; return 1; }
void *eglGetProcAddress(const char *s) { (void)s; return NULL; }

/* egl_common.h declares these; test versions count destroys and invoke hooks. */
void egl_destroy(egl_ctx_data_t *egl) { (void)egl; g_egl_destroy_calls++; g_egl_destroy++; g_egl_inited = false; frontend_driver_destroy_signal_handler_state(); }
void egl_report_error(void) {}
gfx_ctx_proc_t egl_get_proc_address(const char *symbol) { (void)symbol; return NULL; }
void egl_bind_hw_render(egl_ctx_data_t *egl, bool enable) { (void)egl;(void)enable; }
void egl_swap_buffers(void *data) { (void)data; }
void egl_set_swap_interval(egl_ctx_data_t *egl, unsigned interval) { (void)egl;(void)interval; }
void egl_get_video_size(egl_ctx_data_t *egl, unsigned *w, unsigned *h) { (void)egl; *w=720; *h=720; }
bool egl_init_context(egl_ctx_data_t *egl, void *dd, EGLint *maj, EGLint *min, EGLint *n, const EGLint *attrib) {
   (void)dd;(void)attrib; g_egl_init++;
   if (g_fail_step==6) return false;
   egl->dpy = (EGLDisplay)0x1000; *maj=1; *min=4; *n=1; return true;
}
bool egl_create_context(egl_ctx_data_t *egl, const EGLint *attrib) { (void)attrib; g_egl_ctx++; if (g_fail_step==7) return false; egl->ctx=(EGLContext)0x2000; return true; }
bool egl_create_surface(egl_ctx_data_t *egl, void *win) { (void)win; g_egl_surf++; if (g_fail_step==8) return false; egl->surf=(EGLSurface)0x3000; return true; }
void RARCH_LOG(const char *fmt, ...) { (void)fmt; }
void RARCH_ERR(const char *fmt, ...) { (void)fmt; }
void frontend_driver_destroy_signal_handler_state(void) {}

bool g_egl_inited;
input_driver_t input_qnx;
bool video_monitor_get_fps(video_frame_info_t video_info, char *buf, size_t size, char *buf_fps, size_t size_fps) { (void)video_info;(void)buf;(void)size;(void)buf_fps;(void)size_fps; return false; }
void runloop_msg_queue_push(const char *msg, unsigned prio, unsigned duration, bool flush) { (void)msg;(void)prio;(void)duration;(void)flush; }
bool runloop_ctl(enum runloop_ctl_state state, void *data) { (void)state;(void)data; return true; }

static void test_initial_driver_reinit_and_final_shutdown(void)
{
   void *fake = malloc(1024); memset(fake, 0xA5, 1024);
   int i;
   void *q;

   /* A. Initial initialization. */
   reset_counts();
   q = gfx_ctx_qnx_init(fake);
   assert(q != NULL);
   assert(g_ctx_creates == 1 && g_win_creates == 1 && g_winbuf_creates == 1);
   assert(g_winprop_sets >= 2 && g_win_buffers_created);
   assert(g_ev_req == 1 && g_nav_req == 1 && g_nav_lock == 1);
   assert(g_egl_init == 1 && g_egl_ctx == 1 && g_egl_surf == 1);
   assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);

   /* B. Normal driver destroy: EGL goes away, application Screen state stays. */
   gfx_ctx_qnx_destroy(q);
   assert(g_egl_destroy_calls == 1);
   assert(g_win_destroys == 0 && g_ev_stop == 0 && g_nav_stop == 0 && g_ctx_destroys == 0);
   assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);

   /* C/D/E/F. Content-load reinit, Java double AV-info reinit, MRP ordinary
    * reinit and repeated content loads must all preserve the same window. */
   for (i = 0; i < 64; ++i) {
      reset_counters();
      q = gfx_ctx_qnx_init(fake);
      assert(q != NULL);
      assert(g_ctx_creates == 0 && g_win_creates == 0);
      assert(g_winbuf_creates == 0 && g_winprop_sets == 0);
      assert(g_ev_req == 0 && g_nav_req == 0 && g_nav_lock == 0);
      assert(g_egl_init == 1 && g_egl_ctx == 1 && g_egl_surf == 1);
      assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);
      gfx_ctx_qnx_destroy(q);
      assert(g_egl_destroy_calls == 1);
      assert(g_win_destroys == 0 && g_ev_stop == 0 && g_nav_stop == 0 && g_ctx_destroys == 0);
      assert(g_winprop_sets == 0 && g_winbuf_creates == 0);
      assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);
   }

   /* H/I. Final application shutdown releases all Screen state once. */
   reset_counters();
   gfx_ctx_qnx_platform_shutdown();
   assert(g_win_destroys == 1 && g_ev_stop == 1 && g_nav_stop == 1 && g_ctx_destroys == 1);
   assert(screen_ctx == NULL && screen_win == NULL);
   assert(!screen_ctx_owned && !screen_win_owned);
   assert(!screen_events_requested && !navigator_events_requested);
   /* Repeated final shutdown is a no-op. */
   gfx_ctx_qnx_platform_shutdown();
   gfx_ctx_qnx_destroy(NULL);
   assert(g_win_destroys == 1 && g_ev_stop == 1 && g_nav_stop == 1 && g_ctx_destroys == 1);

   for (i = 0; i < 1024; ++i) assert(((unsigned char*)fake)[i] == 0xA5);
   free(fake);
   screen_ctx = NULL; screen_win = NULL;
   free_handles();
}

static void test_reinit_failures_preserve_screen(void)
{
   void *fake = malloc(1024); memset(fake, 0xA5, 1024);
   int step;
   void *q;

   reset_counts();
   q = gfx_ctx_qnx_init(fake);
   assert(q != NULL);
   gfx_ctx_qnx_destroy(q);

   /* G. EGL Display/Context/Surface failures on a reinit must leave the
    * existing application Screen window/events intact.  Window property and
    * buffer creation are one-time first-init operations and are skipped on
    * reinit (asserted above). */
   for (step = 6; step <= 8; ++step) {
      reset_counters();
      g_fail_step = step;
      q = gfx_ctx_qnx_init(fake);
      assert(q == NULL);
      assert(g_egl_destroy_calls == 1);
      assert(g_win_destroys == 0 && g_ev_stop == 0 && g_nav_stop == 0 && g_ctx_destroys == 0);
      assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);
      assert(screen_ctx_owned && screen_win_owned);
      assert(screen_events_requested && navigator_events_requested);
   }

   /* A failed reinit is recoverable: the next reinit reuses the same screen. */
   reset_counters();
   q = gfx_ctx_qnx_init(fake);
   assert(q != NULL);
   assert(g_ctx_creates == 0 && g_win_creates == 0);
   assert(g_winbuf_creates == 0 && g_winprop_sets == 0);
   assert(g_egl_init == 1 && g_egl_ctx == 1 && g_egl_surf == 1);
   assert(screen_ctx == g_ctx_ret && screen_win == g_win_ret);
   gfx_ctx_qnx_destroy(q);

   reset_counters();
   gfx_ctx_qnx_platform_shutdown();
   assert(g_win_destroys == 1 && g_ev_stop == 1 && g_nav_stop == 1 && g_ctx_destroys == 1);
   for (int i = 0; i < 1024; ++i) assert(((unsigned char*)fake)[i] == 0xA5);
   free(fake);
   screen_ctx = NULL; screen_win = NULL;
   free_handles();
}

static void test_fail(int step, int exp_win, int exp_ev_stop, int exp_nav_stop, int exp_ctx, int exp_egl_destroy)
{
   void *fake = malloc(1024); memset(fake, 0xA5, 1024);
   reset_counts();
   g_fail_step = step;
   void *q = gfx_ctx_qnx_init(fake);
   assert(q == NULL);
   assert(g_win_destroys == exp_win);
   assert(g_ev_stop == exp_ev_stop);
   assert(g_nav_stop == exp_nav_stop);
   assert(g_ctx_destroys == exp_ctx);
   assert(g_egl_destroy_calls == exp_egl_destroy);
   assert(screen_ctx == NULL && screen_win == NULL);
   assert(!screen_ctx_owned && !screen_win_owned);
   assert(!screen_events_requested && !navigator_events_requested);
   /* Final cleanup after failed first init must not double-release. */
   gfx_ctx_qnx_platform_shutdown();
   assert(g_win_destroys == exp_win && g_ev_stop == exp_ev_stop);
   assert(g_nav_stop == exp_nav_stop && g_ctx_destroys == exp_ctx);
   for (int i = 0; i < 1024; ++i) assert(((unsigned char*)fake)[i] == 0xA5);
   free(fake);
   free_handles();
}

int main(void)
{
   /* Initialization before any screen state exists is safe. */
   reset_counts();
   gfx_ctx_qnx_platform_shutdown();
   assert(g_win_destroys == 0 && g_ev_stop == 0 && g_nav_stop == 0 && g_ctx_destroys == 0);
   free_handles();

   test_initial_driver_reinit_and_final_shutdown();
   test_reinit_failures_preserve_screen();
   test_fail(1, 0, 0, 0, 0, 1);
   test_fail(2, 0, 0, 0, 1, 1);
   test_fail(3, 0, 1, 0, 1, 1);
   test_fail(4, 0, 1, 1, 1, 1);
   test_fail(6, 0, 1, 1, 1, 1);
   test_fail(7, 0, 1, 1, 1, 1);
   test_fail(5, 0, 1, 1, 1, 1);
   test_fail(8, 1, 1, 1, 1, 1);
   test_fail(9, 1, 1, 1, 1, 1);
   test_fail(10, 1, 1, 1, 1, 1);
   puts("QNX_CTX_REGRESSION_PASS");
   return 0;
}
