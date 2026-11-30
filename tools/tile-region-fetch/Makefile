SHELL := /bin/sh

CXX ?= g++

TARGET = build/tile-region-fetch.exe

SOURCES = src/amap.cpp src/http.cpp src/json.cpp src/main.cpp
OBJECTS = build/amap.obj build/http.obj build/json.obj build/main.obj

CXXFLAGS = -std=c++17 -Wall -O2 -Isrc -c
LDFLAGS = -static-libgcc -static-libstdc++ -lws2_32 -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic

all: $(TARGET)
$(TARGET): $(OBJECTS)
	mkdir -p build
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)
	rm -f $(OBJECTS)

build/%.obj: src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<
.PHONY: all clean

clean:
	rm -rf build
