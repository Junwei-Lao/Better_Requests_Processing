CXX := g++
CXXFLAGS := -std=c++20 -O3 -DNDEBUG -pthread -Wall
LDFLAGS := -pthread
LDLIBS :=

USE_PG ?= 0
ifeq ($(USE_PG),1)
  CXXFLAGS += -DUSE_PG
  LDLIBS += -lpq
endif

BIN := bin
SERVER := $(BIN)/server
CLIENT := $(BIN)/client

SRCS_SERVER := \
  src/main.cpp src/server.cpp src/worker.cpp \
  src/util_args.cpp src/mem_backend.cpp src/pg_backend.cpp

SRCS_CLIENT := src/client.cpp src/util_args.cpp

all: build

$(BIN):
	mkdir -p $(BIN)

build: $(SERVER) $(CLIENT)

$(SERVER): $(SRCS_SERVER) | $(BIN)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS) $(LDLIBS)

$(CLIENT): $(SRCS_CLIENT) | $(BIN)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf bin results/*

run_fifo:
	$(SERVER) --mode fifo

run_batch:
	$(SERVER) --mode batch --batch-max 32 --low-watermark 64 --batch-timeout-us 200

bench_fifo_perf:
	perf stat $(SERVER) --mode fifo

bench_batch_perf:
	perf stat $(SERVER) --mode batch --batch-max 32 --low-watermark 64
