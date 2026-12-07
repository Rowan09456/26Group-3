#ifndef REPORTING_H
#define REPORTING_H

#include <stdbool.h>

void send_https_get(void);
bool https_request_done(void);

bool report_event(
    const char *event,
    bool door_open,
    bool ambient_ok,
    bool password_ok,
    bool person_present,
    const char *rtc_time
);

bool report_new_password(const char *password);

#endif