#include "hassmic_plugin.h"
#include "schedule.h"
#include "zones.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <math.h>
static struct alarm alarms[ALARM_COUNT];
static int active=-1,pending=-1;
static int64_t deadline,snooze_at;
static unsigned phase;
static int16_t pcm[320];
static size_t offset=sizeof pcm;
static int64_t clock_seconds(clockid_t id){struct timespec t;return clock_gettime(id,&t)==0?t.tv_sec:-1;}
static int save(void){int why=0;int r=hm_store_put("alarms-v1",alarms,sizeof alarms,&why);if(r<0)hm_log("Storage failed: %d",why);return r;}
static void status(const char *s){hm_entity_state("status",s);}
static void publish(int i){char key[16],value[80];struct alarm *a=&alarms[i];snprintf(key,sizeof key,"alarm%d",i+1);snprintf(value,sizeof value,"%s %02d:%02d days=%d",a->enabled?"On":"Off",a->hour,a->minute,a->days);hm_entity_state(key,value);}
static void end(void){if(active>=0){hm_music_state(HM_MUSIC_STOPPED,"","");hm_music_close();}active=-1;status("Idle");}
static int start(int i){int why=0;if(active>=0)return -1;if(hm_music_open(16000,1,&why)<0){hm_log("Audio open failed: %d",why);status("Audio unavailable");return -1;}active=i;deadline=clock_seconds(CLOCK_MONOTONIC)+300;phase=0;offset=sizeof pcm;hm_music_state(HM_MUSIC_PLAYING,"Alarm","Local alarms");status("Ringing");return 0;}
static void ready(void *ctx){(void)ctx;size_t n=0;struct alarm tmp[ALARM_COUNT];if(hm_store_get("alarms-v1",tmp,sizeof tmp,&n)==0&&n==sizeof tmp)memcpy(alarms,tmp,n);status("Idle");for(int i=0;i<ALARM_COUNT;i++)publish(i);}
static void tick(void *ctx){(void)ctx;int64_t t=clock_seconds(CLOCK_REALTIME),m=clock_seconds(CLOCK_MONOTONIC);if(m<0)return;if(active>=0&&m>=deadline)end();if(pending>=0&&m>=snooze_at&&active<0){if(!start(pending))pending=-1;}if(!hm_info()->clock_set||t<0)return;int off;if(zone_offset(hm_info()->zone,t,&off))return;int64_t local=t+off;for(int i=0;i<ALARM_COUNT;i++)if(alarm_due(&alarms[i],local)&&active<0&&!start(i)){alarms[i].last_day=local/86400;save();}}
static void writable(void *ctx,int fd){(void)ctx;for(int j=0;j<4;j++){if(offset==sizeof pcm){for(unsigned k=0;k<320;k++,phase++){unsigned p=phase%16000;pcm[k]=p<8000?(int16_t)(6000*sin(6.283185307179586*880.0*p/16000.0)):0;}offset=0;}ssize_t n=write(fd,(char*)pcm+offset,sizeof pcm-offset);if(n>0)offset+=(size_t)n;else{if(n<0&&errno!=EAGAIN&&errno!=EINTR)end();return;}}}
static void music(void *ctx,int cmd,int why){(void)ctx;(void)why;if(cmd==HM_MCMD_STOP||cmd==HM_MCMD_PAUSE)end();}
static const char *arg(const struct hm_arg *a,int n,const char *key){for(int i=0;i<n;i++)if(!strcmp(a[i].name,key))return a[i].value;return "";}
static int number(const char *s,int min,int max){char *e;long v=strtol(s,&e,10);return *s&&!*e&&v>=min&&v<=max?(int)v:-1;}
static void action(void *ctx,const char *name,int from,const struct hm_arg *a,int n){(void)ctx;(void)from;if(!strcmp(name,"dismiss")){pending=-1;end();return;}if(!strcmp(name,"snooze")){if(active>=0){pending=active;snooze_at=clock_seconds(CLOCK_MONOTONIC)+540;end();status("Snoozed");}return;}if(!strcmp(name,"test")){start(0);return;}int i=number(arg(a,n,"slot"),1,ALARM_COUNT)-1;if(i<0){status("Invalid slot");return;}struct alarm old=alarms[i];if(!strcmp(name,"remove"))memset(&alarms[i],0,sizeof alarms[i]);else if(!strcmp(name,"enable"))alarms[i].enabled=1;else if(!strcmp(name,"disable"))alarms[i].enabled=0;else if(!strcmp(name,"set")){int h=number(arg(a,n,"hour"),0,23),m=number(arg(a,n,"minute"),0,59),d=number(arg(a,n,"days"),1,127);if(h<0||m<0||d<0){status("Invalid schedule");return;}alarms[i]=(struct alarm){1,h,m,d,-1};}else return;if(save()<0){alarms[i]=old;status("Storage failed");return;}publish(i);status("Saved");}
static void button(void *ctx,int key,int how){(void)ctx;if(key==HM_BUTTON_ACTION&&how==HM_BUTTON_PRESS&&active>=0)end();}
int main(void){const struct hm_callbacks cb={.ready=ready,.tick=tick,.music_writable=writable,.music_cmd=music,.action=action,.button=button};return hm_run(&cb,NULL)!=0;}
