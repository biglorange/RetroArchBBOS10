#ifndef MOCK_BPS_NAV_H
#define MOCK_BPS_NAV_H
#include <stdbool.h>
int navigator_request_events(int flags);
int navigator_stop_events(int flags);
int navigator_rotation_lock(bool locked);
int navigator_get_domain(void);
#endif
