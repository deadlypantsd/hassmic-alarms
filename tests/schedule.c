#include "../src/schedule.h"
#include <assert.h>
int main(void){
 struct alarm a={1,7,30,1<<4,-1};
 assert(alarm_due(&a,27000));
 assert(!alarm_due(&a,27060));
 assert(!alarm_due(&a,86400+27000));
 a.last_day=0;assert(!alarm_due(&a,27000));
 a.last_day=-1;a.enabled=0;assert(!alarm_due(&a,27000));
 return 0;
}
