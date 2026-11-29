SHELL := /bin/sh

CXX ?= g++

TARGET = build/mapdl.exe

SOURCES = src/amap.cpp src/geo.cpp src/http.cpp src/img.cpp src/main.cpp src/merge.cpp src/region.cpp src/task.cpp src/url.cpp
OBJECTS = build/amap.obj build/geo.obj build/http.obj build/img.obj build/main.obj build/merge.obj build/region.obj build/task.obj build/url.obj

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
