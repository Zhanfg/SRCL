# SPDX-License-Identifier: GPL-2.0-only
CC ?= cc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Werror -pedantic
.PHONY: all test clean
all: build/test_conflict
build/test_conflict: core/src/conflict.c tests/test_conflict.c core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include core/src/conflict.c tests/test_conflict.c -o $@
test: all
	./build/test_conflict
clean:
	rm -rf build
all: build/test_admission
build/test_admission: core/src/admission.c core/src/conflict.c tests/test_admission.c core/include/srcl/admission.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Icore/include core/src/admission.c core/src/conflict.c tests/test_admission.c -o $@
.PHONY: test-admission
test-admission: build/test_admission
	timeout 15 ./build/test_admission
test: test-admission
