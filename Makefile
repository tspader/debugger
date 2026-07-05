ROOT        := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
HOST_TRIPLE := $(shell uname -m)-linux-gnu
TRIPLE      ?= $(HOST_TRIPLE)

BUILD := $(ROOT)/.build
WORK  := $(BUILD)/work/$(TRIPLE)
STORE := $(BUILD)/store/$(TRIPLE)
BIN   := $(STORE)/bin/dbg

.PHONY: all build configure fetch run test clean
all: build
	@ln -sfn $(STORE) $(ROOT)/build
	@echo "build -> $(STORE)"

build: configure
	@cmake --build $(WORK) --parallel

configure: fetch
	@cmake -S $(ROOT) -B $(WORK) -DTRIPLE=$(TRIPLE)

fetch:
	@cmake -P $(ROOT)/cmake/fetch.cmake

run: all
	@$(ROOT)/build/bin/dbg

test: build
	@$(STORE)/bin/test_hl
	@$(STORE)/bin/test_input
	@$(STORE)/bin/test_pick
	@$(STORE)/bin/test_dbg

clean:
	rm -rf $(BUILD) $(ROOT)/build
