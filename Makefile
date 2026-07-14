ROOT        := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
HOST_ARCH   := $(subst arm64,aarch64,$(shell uname -m))
ifeq ($(shell uname -s),Darwin)
HOST_TRIPLE := $(HOST_ARCH)-apple-darwin
else
HOST_TRIPLE := $(HOST_ARCH)-linux-gnu
endif
TRIPLE      ?= $(HOST_TRIPLE)

BUILD := $(ROOT)/.build
WORK  := $(BUILD)/work/$(TRIPLE)
STORE := $(BUILD)/store/$(TRIPLE)
BIN   := $(STORE)/bin/dbg

.PHONY: all build configure fetch run test gen clean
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
	@$(STORE)/bin/test_state
	@$(STORE)/bin/test_project
	@$(STORE)/bin/test_dbg

gen: build
	@$(STORE)/bin/codegen $(ROOT)/src/schema/state.jtd.json $(ROOT)/tools/templates $(ROOT)/src/gen

clean:
	rm -rf $(BUILD) $(ROOT)/build
