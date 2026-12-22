# Host build and test of the portable core. Amiga targets are added later.
CC     ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra
override CFLAGS += -Iupstream -Icore -DLZ4_HEAPMODE=1 -DLZ4_USER_MEMORY_FUNCTIONS=1

UPSTREAM = upstream/lz4.c upstream/lz4hc.c upstream/lz4frame.c upstream/xxhash.c
CORE     = core/lz4core.c

.PHONY: test asan clean
test: build/test_core
	build/test_core
asan:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
build/test_core: tests/test_core.c $(CORE) $(UPSTREAM) | build
	$(CC) $(CFLAGS) -o $@ $^
build:
	mkdir -p build
clean:
	rm -rf build
