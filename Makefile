SHELL := /bin/sh

export PATH := /mingw64/bin:/mingw32/bin:/usr/bin:$(PATH)

CXX ?= g++

TARGET = build/mapdl.exe

SOURCES = src/geo.cpp src/http.cpp src/img.cpp src/json.cpp src/main.cpp src/merge.cpp src/regiondb.cpp src/task.cpp src/url.cpp
OBJECTS = build/geo.obj build/http.obj build/img.obj build/json.obj build/main.obj build/merge.obj build/regiondb.obj build/task.obj build/url.obj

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
