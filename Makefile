# Host build and test of the portable core. The Amiga build is Makefile.amiga.
CC     ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra
override CFLAGS += -Iupstream -Icore -DLZ4_HEAPMODE=1 -DLZ4F_HEAPMODE=1 -DLZ4_USER_MEMORY_FUNCTIONS=1

# Per system: the amiga-dev container shares this directory.
B        = build/host-$(shell uname -s)

UPSTREAM = upstream/lz4.c upstream/lz4hc.c upstream/lz4frame.c upstream/xxhash.c
CORE     = core/lz4core.c

.PHONY: test asan clean
test: $(B)/test_core $(B)/host_client $(B)/test_corpus
	$(B)/test_core
	$(B)/host_client
	$(B)/test_corpus tests/
asan:
	$(MAKE) clean
	$(MAKE) test CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"
$(B)/test_core: tests/test_core.c $(CORE) $(UPSTREAM) | $(B)
	$(CC) $(CFLAGS) -o $@ $^
$(B)/host_client: tests/test_library.c $(CORE) $(UPSTREAM) | $(B)
	$(CC) $(CFLAGS) -DLZ4_DISABLE_DEPRECATE_WARNINGS -o $@ $^
$(B)/test_corpus: tests/test_corpus.c $(CORE) $(UPSTREAM) | $(B)
	$(CC) $(CFLAGS) -o $@ $^
$(B):
	mkdir -p $@
clean:
	rm -rf build
