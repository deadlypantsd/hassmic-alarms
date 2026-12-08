#ifndef ALARM_SCHEDULE_H
#define ALARM_SCHEDULE_H
#include <stdint.h>
#define ALARM_COUNT 8
struct alarm { int enabled, hour, minute, days; int64_t last_day; };
static inline int alarm_due(const struct alarm *a, int64_t local_seconds) {
    if(local_seconds<0 || !a->enabled) return 0;
    int64_t day=local_seconds/86400;
    int minute=(int)(local_seconds%86400)/60;
    int weekday=(int)((day+4)%7);
    return a->last_day!=day && (a->days&(1<<weekday)) &&
        minute==a->hour*60+a->minute;
}
#endif
