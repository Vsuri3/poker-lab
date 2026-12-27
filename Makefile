CXX      ?= c++
CXXFLAGS ?= -O3
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic -pthread
PYTHON   := .venv/bin/python
READY    := .venv/.ready
HEADERS  := $(wildcard engine/*.hpp)

# On a Mac with several SDKs installed, xcrun can pick one that is newer than the linker.
# This is the one the command line tools were shipped with.
MAC_SDK  := /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk
ifneq ($(wildcard $(MAC_SDK)),)
export SDKROOT ?= $(MAC_SDK)
endif

.PHONY: all setup report shove figures test clean

all: build/poker

build/poker: engine/main.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/test_engine: tests/test_engine.cpp $(HEADERS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -Iengine $< -o $@

$(READY): requirements.txt
	python3 -m venv .venv
	$(PYTHON) -m pip install --quiet --disable-pip-version-check -r requirements.txt
	@touch $@

setup: build/poker $(READY)

report shove figures: setup
	PYTHONPATH=src $(PYTHON) -m poker $@

test: setup build/test_engine
	./build/test_engine
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests

clean:
	rm -rf build
