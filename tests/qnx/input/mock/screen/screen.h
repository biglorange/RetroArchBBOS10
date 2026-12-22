#ifndef MOCK_SCREEN_H
#define MOCK_SCREEN_H
#include <stdint.h>
typedef struct mock_screen_context *screen_context_t;
typedef struct mock_screen_device *screen_device_t;
typedef struct mock_screen_window *screen_window_t;
typedef struct mock_screen_event *screen_event_t;
typedef struct mock_screen_display *screen_display_t;
enum {
 SCREEN_EVENT_MTOUCH_TOUCH=1, SCREEN_EVENT_MTOUCH_RELEASE, SCREEN_EVENT_MTOUCH_MOVE,
 SCREEN_EVENT_KEYBOARD, SCREEN_EVENT_GAMEPAD, SCREEN_EVENT_JOYSTICK, SCREEN_EVENT_DEVICE,
 SCREEN_PROPERTY_BUTTONS, SCREEN_PROPERTY_ANALOG0, SCREEN_PROPERTY_ANALOG1,
 SCREEN_PROPERTY_DISPLACEMENT, SCREEN_PROPERTY_TOUCH_ID, SCREEN_PROPERTY_SOURCE_POSITION,
 SCREEN_PROPERTY_TYPE, SCREEN_PROPERTY_DEVICE, SCREEN_PROPERTY_ATTACHED,
 SCREEN_PROPERTY_ID, SCREEN_PROPERTY_VENDOR, SCREEN_PROPERTY_PRODUCT,
 SCREEN_PROPERTY_BUTTON_COUNT, SCREEN_PROPERTY_ANALOG_COUNT, SCREEN_PROPERTY_SOURCE_SIZE,
 SCREEN_PROPERTY_SOURCE_POSITION2, SCREEN_PROPERTY_ID_STRING,
 SCREEN_PROPERTY_DEVICE_COUNT, SCREEN_PROPERTY_DEVICES,
 SCREEN_PROPERTY_KEY_FLAGS, SCREEN_PROPERTY_KEY_CAP, SCREEN_PROPERTY_KEY_MODIFIERS,
 SCREEN_PROPERTY_KEY_SCAN, SCREEN_PROPERTY_KEY_SYM
};
int screen_get_domain(void);
int screen_get_event_property_iv(screen_event_t e, int p, int *v);
int screen_get_event_property_pv(screen_event_t e, int p, void **v);
int screen_get_context_property_iv(screen_context_t c, int p, int *v);
int screen_get_context_property_pv(screen_context_t c, int p, void **v);
int screen_get_device_property_iv(screen_device_t d, int p, int *v);
int screen_get_device_property_cv(screen_device_t d, int p, int n, char *v);

int screen_get_device_property_iv(screen_device_t d, int p, int *v);
int screen_get_device_property_cv(screen_device_t d, int p, int n, char *v);
int screen_get_event_property_cv(screen_event_t e, int p, int n, char *v);
#endif
