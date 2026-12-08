HASSMIC ?= ../echo-dot-assist
ZONES ?= America/New_York UTC Etc/UTC
ZIG ?= zig
.PHONY: all clean test package FORCE
all: build/plugin
build/zones.h: tools/zones.py FORCE
	mkdir -p build
	python3 $< $(ZONES) > $@.tmp
	cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@
build/plugin: Makefile src/alarms.c src/schedule.h build/zones.h
	$(ZIG) cc -target arm-linux-musleabi -Os -static -s -Wall -Wextra -Wl,-z,noexecstack -Ibuild -I$(HASSMIC)/sdk src/alarms.c $(HASSMIC)/sdk/hmplugin.c -lm -o $@
test:
	mkdir -p build
	cc -Wall -Wextra -Werror tests/schedule.c -o build/test-schedule
	build/test-schedule
clean:
	rm -rf build

package: build/plugin
	python3 tools/package.py --hassmic $(HASSMIC)
FORCE:
