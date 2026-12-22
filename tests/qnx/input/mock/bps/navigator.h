#ifndef MOCK_BPS_NAV_H
#define MOCK_BPS_NAV_H
#include <bps/event.h>
int navigator_get_domain(void);
int navigator_event_get_event(bps_event_t *e);
int navigator_event_get_window_state(bps_event_t *e);
int navigator_event_get_device_id(bps_event_t *e);
int navigator_event_get_syskey_key(bps_event_t *e);
typedef int navigator_window_state_t;
int navigator_event_get_window_state(bps_event_t *e);
enum { NAVIGATOR_SYSKEY_PRESS=10, NAVIGATOR_SYSKEY_BACK, NAVIGATOR_SYSKEY_SEND,
 NAVIGATOR_SYSKEY_END, NAVIGATOR_SWIPE_DOWN, NAVIGATOR_WINDOW_STATE,
 NAVIGATOR_WINDOW_THUMBNAIL, NAVIGATOR_WINDOW_INVISIBLE, NAVIGATOR_WINDOW_FULLSCREEN=20,
 NAVIGATOR_EXIT=21, NAVIGATOR_ORIENTATION=22 };
#endif
