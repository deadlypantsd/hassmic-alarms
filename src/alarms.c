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
static struct record { struct alarm a; int id,snooze; char name[48]; } *records;
static size_t count;
static int next_id=1, storage_ok=1;
static int64_t published_minute=-1;
static unsigned char queued[16000/sizeof(struct record)+1];
static int index_of(int id){for(size_t i=0;i<count;i++)if(records[i].id==id)return (int)i;return -1;}
static int append(struct record r){if((count+1)*sizeof r>16000)return -1;void *p=realloc(records,(count+1)*sizeof r);if(!p)return -1;records=p;records[count++]=r;return 0;}
static int active=-1,pending=-1;
static int64_t deadline,snooze_at;
static unsigned phase;
static int16_t pcm[320];
static size_t offset=sizeof pcm;
static int64_t clock_seconds(clockid_t id){struct timespec t;return clock_gettime(id,&t)==0?t.tv_sec:-1;}
static int save(void){int why=0;int r=hm_store_put("alarms-v2",records,count*sizeof *records,&why);if(r<0)hm_log("Storage failed: %d",why);return r;}
static void status(const char *s){hm_entity_state("status",s);}
static void next_alarm(void){int64_t t=clock_seconds(CLOCK_REALTIME);int off;char b[64];if(!hm_info()->clock_set||t<0||zone_offset(hm_info()->zone,t,&off)){hm_entity_state("next","Clock unavailable");hm_entity_state("next_name","None");return;}int64_t best=INT64_MAX;int idx=-1;for(size_t i=0;i<count;i++){struct alarm *a=&records[i].a;if(!a->enabled)continue;for(int d=0;d<=7;d++){int64_t day=(t+off)/86400+d;int64_t local=day*86400+a->hour*3600+a->minute*60;if(!(a->days&(1<<((day+4)%7)))||a->last_day==day||local<t+off)continue;if(local<best){best=local;idx=i;}break;}}if(idx<0){hm_entity_state("next","None");hm_entity_state("next_name","None");return;}time_t x=(time_t)best;struct tm tm;if(gmtime_r(&x,&tm)&&strftime(b,sizeof b,"%a %Y-%m-%d %H:%M",&tm))hm_entity_state("next",b);hm_entity_state("next_name",records[idx].name);}
static void publish(void){char b[256];snprintf(b,sizeof b,"%zu",count);hm_entity_state("count",b);hm_entity_state("ringing",active>=0?"ON":"OFF");hm_entity_state("snoozed",pending>=0?"ON":"OFF");int i=index_of(active);hm_entity_state("active",i>=0?records[i].name:active==0?"Test":"None");next_alarm();}
static void end(void){if(active>=0){hm_music_state(HM_MUSIC_STOPPED,"","");hm_music_close();}active=-1;status("Idle");publish();}
static int start(int i){int why=0;if(active>=0)return -1;if(hm_music_open(16000,1,&why)<0){hm_log("Audio open failed: %d",why);status("Audio unavailable");return -1;}active=i;deadline=clock_seconds(CLOCK_MONOTONIC)+300;phase=0;offset=sizeof pcm;int j=index_of(i);hm_music_state(HM_MUSIC_PLAYING,j>=0?records[j].name:"Alarm test","Local alarms");status("Ringing");publish();return 0;}
static void ready(void *ctx){(void)ctx;size_t n=0;int r=hm_store_get("alarms-v2",NULL,0,&n);if(r==0&&n<=16000&&n%sizeof *records==0){if(n){records=malloc(n);if(records&&hm_store_get("alarms-v2",records,n,&n)==0&&n<=16000&&n%sizeof *records==0)count=n/sizeof *records;else storage_ok=0;}}else if(r==1){struct alarm old[ALARM_COUNT];if(hm_store_get("alarms-v1",old,sizeof old,&n)==0&&n==sizeof old){for(int i=0;i<ALARM_COUNT;i++)if(old[i].days){struct record v={.a=old[i],.id=i+1,.snooze=9};snprintf(v.name,sizeof v.name,"Alarm %d",i+1);append(v);}if(save()<0)storage_ok=0;}}else storage_ok=0;for(size_t i=0;i<count;i++)if(records[i].id>=next_id)next_id=records[i].id+1;status(storage_ok?"Idle":"Storage unavailable");publish();}
static void tick(void *ctx){(void)ctx;int64_t t=clock_seconds(CLOCK_REALTIME),m=clock_seconds(CLOCK_MONOTONIC);if(m<0)return;if(active>=0&&m>=deadline)end();if(pending>=0&&m>=snooze_at&&active<0){if(!start(pending)){pending=-1;publish();}}if(!hm_info()->clock_set||t<0||!storage_ok)return;if(t/60!=published_minute){published_minute=t/60;next_alarm();}int off;if(zone_offset(hm_info()->zone,t,&off))return;int64_t local=t+off;int changed=0;for(size_t i=0;i<count;i++)if(alarm_due(&records[i].a,local)){queued[i]=1;records[i].a.last_day=local/86400;changed=1;}if(changed)save();if(active<0)for(size_t i=0;i<count;i++)if(queued[i]){if(!start(records[i].id))queued[i]=0;break;}}
static void writable(void *ctx,int fd){(void)ctx;for(int j=0;j<4;j++){if(offset==sizeof pcm){for(unsigned k=0;k<320;k++,phase++){unsigned p=phase%16000;pcm[k]=p<8000?(int16_t)(6000*sin(6.283185307179586*880.0*p/16000.0)):0;}offset=0;}ssize_t n=write(fd,(char*)pcm+offset,sizeof pcm-offset);if(n>0)offset+=(size_t)n;else{if(n<0&&errno!=EAGAIN&&errno!=EINTR)end();return;}}}
static void music(void *ctx,int cmd,int why){(void)ctx;(void)why;if(cmd==HM_MCMD_STOP||cmd==HM_MCMD_PAUSE)end();}
static const char *arg(const struct hm_arg *a,int n,const char *key){for(int i=0;i<n;i++)if(!strcmp(a[i].name,key))return a[i].value;return "";}
static int number(const char *s,int min,int max){char *e;long v=strtol(s,&e,10);return *s&&!*e&&v>=min&&v<=max?(int)v:-1;}
static void action(void *ctx,const char *name,int from,const struct hm_arg *a,int n){(void)ctx;(void)from;if(!strcmp(name,"dismiss")){pending=-1;end();return;}if(!strcmp(name,"snooze")){if(active>=0){int i=index_of(active);pending=active;snooze_at=clock_seconds(CLOCK_MONOTONIC)+60*(i>=0?records[i].snooze:1);end();status("Snoozed");publish();}return;}if(!strcmp(name,"test")){start(0);return;}if(!storage_ok){status("Storage unavailable");return;}if(!strcmp(name,"inspect")){int p=number(arg(a,n,"position"),1,(int)count);char b[160];if(p<0){hm_entity_state("details","No such position");return;}struct record *r=&records[p-1];snprintf(b,sizeof b,"ID %d | %s | %02d:%02d | days=%d | %s | snooze=%d min",r->id,r->name,r->a.hour,r->a.minute,r->a.days,r->a.enabled?"On":"Off",r->snooze);hm_entity_state("details",b);return;}int create=!strcmp(name,"create");int id=number(arg(a,n,"id"),1,2147483646),i=index_of(id);if(!create&&i<0){status("Unknown alarm ID");return;}struct record v={0};if(!create)v=records[i];if(create||!strcmp(name,"update")){int h=number(arg(a,n,"hour"),0,23),m=number(arg(a,n,"minute"),0,59),d=number(arg(a,n,"days"),1,127),z=number(arg(a,n,"snooze"),1,30);const char *label=arg(a,n,"name");if(h<0||m<0||d<0||z<0||!*label||strlen(label)>=sizeof v.name){status("Invalid schedule");return;}v.a=(struct alarm){create?1:v.a.enabled,h,m,d,create?-1:v.a.last_day};v.snooze=z;snprintf(v.name,sizeof v.name,"%s",label);if(create){v.id=next_id++;if(append(v)){status("Storage full");return;}}else records[i]=v;}else if(!strcmp(name,"remove")){if(active==id)end();if(pending==id)pending=-1;memmove(records+i,records+i+1,(count-i-1)*sizeof *records);memmove(queued+i,queued+i+1,count-i-1);queued[count-1]=0;count--;}else if(!strcmp(name,"enable"))records[i].a.enabled=1;else if(!strcmp(name,"disable")){records[i].a.enabled=0;queued[i]=0;if(pending==id)pending=-1;}else return;status(save()<0?"Storage failed":"Saved");publish();}
static void button(void *ctx,int key,int how){(void)ctx;if(key==HM_BUTTON_ACTION&&how==HM_BUTTON_PRESS&&active>=0)end();}
int main(void){const struct hm_callbacks cb={.ready=ready,.tick=tick,.music_writable=writable,.music_cmd=music,.action=action,.button=button};return hm_run(&cb,NULL)!=0;}
