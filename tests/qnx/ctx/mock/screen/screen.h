#ifndef MOCK_SCREEN_H
#define MOCK_SCREEN_H
#include <EGL/egl.h>
typedef struct mock_context *screen_context_t;
typedef struct mock_window *screen_window_t;
typedef struct mock_display *screen_display_t;
typedef struct mock_event *screen_event_t;
typedef struct mock_device *screen_device_t;
typedef struct { int width, height; } screen_display_mode_t;
enum {
 SCREEN_FORMAT_RGBX8888=1, SCREEN_PROPERTY_FORMAT, SCREEN_PROPERTY_USAGE,
 SCREEN_PROPERTY_DISPLAY, SCREEN_PROPERTY_SIZE, SCREEN_PROPERTY_MODE,
 SCREEN_PROPERTY_BUFFER_SIZE, SCREEN_PROPERTY_ROTATION, SCREEN_PROPERTY_DPI,
 SCREEN_USAGE_OPENGL_ES2=1, SCREEN_USAGE_ROTATION=2, SCREEN_USAGE_OPENGL_ES3=4,
 SCREEN_PROPERTY_RENDER_BUFFERS=10
};
int screen_create_context(screen_context_t *ctx, int flags);
int screen_destroy_context(screen_context_t ctx);
int screen_create_window(screen_window_t *win, screen_context_t ctx);
int screen_destroy_window(screen_window_t win);
int screen_set_window_property_iv(screen_window_t win, int p, const int *v);
int screen_get_window_property_iv(screen_window_t win, int p, int *v);
int screen_get_window_property_pv(screen_window_t win, int p, void **v);
int screen_get_display_property_iv(screen_display_t d, int p, int *v);
int screen_get_display_property_pv(screen_display_t d, int p, void **v);
int screen_create_window_buffers(screen_window_t win, int count);
int screen_get_event_property_iv(screen_event_t e, int p, int *v);
int screen_get_event_property_pv(screen_event_t e, int p, void **v);
int screen_get_context_property_iv(screen_context_t c, int p, int *v);
int screen_get_context_property_pv(screen_context_t c, int p, void **v);
int screen_get_device_property_iv(screen_device_t d, int p, int *v);
int screen_get_device_property_cv(screen_device_t d, int p, int n, char *v);
int screen_get_domain(void);
#endif
