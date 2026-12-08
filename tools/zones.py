import datetime as dt
import zoneinfo
import sys
import json
UTC=dt.timezone.utc
start=int(dt.datetime(2025,1,1,tzinfo=UTC).timestamp())
end=int(dt.datetime(2040,1,1,tzinfo=UTC).timestamp())
zones=sys.argv[1:] or ["America/New_York","UTC","Etc/UTC"]
print('#include <stdint.h>\n#include <string.h>')
print('struct transition { int64_t at; int offset; };')
for i,name in enumerate(zones):
    z=zoneinfo.ZoneInfo(name)
    def off(t): return int(dt.datetime.fromtimestamp(t,UTC).astimezone(z).utcoffset().total_seconds())
    prev=off(start)
    print(f'static const struct transition z{i}[]={{'+'{'+f'{start},{prev}'+'},')
    for t in range(start+21600,end,21600):
        cur=off(t)
        if cur!=prev:
            lo,hi=t-21600,t
            while hi-lo>1:
                mid=(lo+hi)//2
                if off(mid)==prev: lo=mid
                else: hi=mid
            print('{'+f'{hi},{cur}'+'},')
            prev=cur
    print('};')
print('static int zone_offset(const char *name,int64_t t,int *out){')
print(f'if(t<{start}LL || t>={end}LL)return -1;')
for i,name in enumerate(zones):
    print(f'if(!strcmp(name,{json.dumps(name)})){{size_t j=0;while(j+1<sizeof z{i}/sizeof z{i}[0] && z{i}[j+1].at<=t)j++;*out=z{i}[j].offset;return 0;}}')
print('return -1;}')
