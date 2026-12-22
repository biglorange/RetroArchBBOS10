#ifndef MOCK_BPS_EVENT_H
#define MOCK_BPS_EVENT_H
typedef struct mock_bps_event bps_event_t;
#define BPS_SUCCESS 0
int bps_get_event(bps_event_t **e, int timeout);
int bps_event_get_domain(bps_event_t *e);
unsigned bps_event_get_code(bps_event_t *e);
int bps_get_event(bps_event_t **e, int timeout);
screen_event_t screen_event_get_event(bps_event_t *e);
#endif
