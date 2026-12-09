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
all: build/test_index
build/test_index: core/src/index.c core/src/conflict.c tests/test_index.c core/include/srcl/index.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include core/src/index.c core/src/conflict.c tests/test_index.c -o $@
.PHONY: test-index bench-index
test-index: build/test_index
	./build/test_index
test: test-index
build/index_bench: core/src/index.c core/src/conflict.c benchmarks/index_bench.c core/include/srcl/index.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include core/src/index.c core/src/conflict.c benchmarks/index_bench.c -o $@
bench-index: build/index_bench
	./build/index_bench
all: build/test_dynamic_index
build/test_dynamic_index: core/src/dynamic_index.c core/src/conflict.c tests/test_dynamic_index.c core/include/srcl/dynamic_index.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include core/src/dynamic_index.c core/src/conflict.c tests/test_dynamic_index.c -o $@
.PHONY: test-dynamic bench-dynamic
test-dynamic: build/test_dynamic_index
	./build/test_dynamic_index
test: test-dynamic
build/dynamic_bench: core/src/dynamic_index.c core/src/index.c core/src/conflict.c benchmarks/dynamic_bench.c core/include/srcl/dynamic_index.h core/include/srcl/index.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include core/src/dynamic_index.c core/src/index.c core/src/conflict.c benchmarks/dynamic_bench.c -o $@
bench-dynamic: build/dynamic_bench
	./build/dynamic_bench
all: build/test_adaptive
build/test_adaptive: core/src/adaptive.c core/src/dynamic_index.c core/src/conflict.c tests/test_adaptive.c core/include/srcl/adaptive.h core/include/srcl/dynamic_index.h core/include/srcl/admission.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Icore/include core/src/adaptive.c core/src/dynamic_index.c core/src/conflict.c tests/test_adaptive.c -o $@
.PHONY: test-adaptive
test-adaptive: build/test_adaptive
	timeout 90 ./build/test_adaptive
test: test-adaptive
all: build/test_partitioned
build/test_partitioned: core/src/partitioned.c core/src/conflict.c tests/test_partitioned.c core/include/srcl/partitioned.h core/include/srcl/admission.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Icore/include core/src/partitioned.c core/src/conflict.c tests/test_partitioned.c -o $@
.PHONY: test-partitioned
test-partitioned: build/test_partitioned
	timeout 90 ./build/test_partitioned
test: test-partitioned
all: build/test_compact
build/test_compact: core/src/compact.c core/src/partitioned.c core/src/conflict.c tests/test_compact.c core/include/srcl/compact.h core/include/srcl/partitioned.h core/include/srcl/admission.h core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Icore/include core/src/compact.c core/src/partitioned.c core/src/conflict.c tests/test_compact.c -o $@
.PHONY: test-compact
test-compact: build/test_compact
	timeout 90 ./build/test_compact
test: test-compact
build/partition_bench: benchmarks/partition_bench.c core/src/compact.c core/src/partitioned.c core/src/conflict.c core/include/srcl/compact.h core/include/srcl/partitioned.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Icore/include core/src/compact.c core/src/partitioned.c core/src/conflict.c benchmarks/partition_bench.c -o $@
.PHONY: bench-partition
bench-partition: build/partition_bench
	timeout 120 ./build/partition_bench
all: build/test_runtime
build/test_runtime: runtime/srcl_runtime.c runtime/srcl_runtime.h core/src/conflict.c tests/test_runtime.c core/include/srcl/conflict.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icore/include -Iruntime core/src/conflict.c runtime/srcl_runtime.c tests/test_runtime.c -o $@
.PHONY: test-runtime
test-runtime: build/test_runtime
	timeout 30 ./build/test_runtime
test: test-runtime
all: build/test_broker build/runtimed
build/test_broker: runtime/src/broker.c runtime/tests/smoke.c runtime/include/srcl/runtime.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Iruntime/include runtime/src/broker.c runtime/tests/smoke.c -o $@
build/runtimed: runtime/src/broker.c runtime/src/runtimed.c runtime/include/srcl/runtime.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Iruntime/include runtime/src/broker.c runtime/src/runtimed.c -o $@
.PHONY: test-broker
test-broker: build/test_broker
	timeout 30 ./build/test_broker
test: test-broker
all: build/test_broker_boundaries
build/test_broker_boundaries: runtime/src/broker.c runtime/tests/boundaries.c runtime/include/srcl/runtime.h
	mkdir -p build
	$(CC) $(CFLAGS) -pthread -Iruntime/include runtime/src/broker.c runtime/tests/boundaries.c -o $@
.PHONY: test-broker-boundaries
test-broker-boundaries: build/test_broker_boundaries
	timeout 60 ./build/test_broker_boundaries
test: test-broker-boundaries
