HASSMIC ?= ../echo-dot-assist
ZONES ?= America/New_York UTC Etc/UTC
ZIG ?= zig
.PHONY: all clean test
all: build/plugin
build/zones.h: tools/zones.py
	mkdir -p build
	python3 $< $(ZONES) > $@.tmp
	mv $@.tmp $@
build/plugin: src/alarms.c src/schedule.h build/zones.h
	$(ZIG) cc -target arm-linux-musleabi -O2 -static -Wall -Wextra -Wl,-z,noexecstack -Ibuild -I$(HASSMIC)/sdk src/alarms.c $(HASSMIC)/sdk/hmplugin.c -lm -o $@
test:
	mkdir -p build
	cc -Wall -Wextra -Werror tests/schedule.c -o build/test-schedule
	build/test-schedule
clean:
	rm -rf build
