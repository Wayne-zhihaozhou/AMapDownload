SHELL := /bin/sh

# Build with the active C++ compiler (MSYS2 ucrt64 GCC by default). Override via: make CXX=/path/to/g++
CXX ?= g++

TARGET = build/mapdl.exe

SOURCES = src/geo.cpp src/http.cpp src/img.cpp src/main.cpp src/merge.cpp src/platform.cpp src/provider.cpp src/task.cpp src/url.cpp
OBJECTS = build/geo.obj build/http.obj build/img.obj build/main.obj build/merge.obj build/platform.obj build/provider.obj build/task.obj build/url.obj

CXXFLAGS = -std=c++17 -Wall -O2 -Isrc -c
LDFLAGS = -lws2_32

all: $(TARGET)
$(TARGET): $(OBJECTS)
	mkdir -p build
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

build/%.obj: src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<
.PHONY: all clean

clean:
	rm -rf build
