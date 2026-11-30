SHELL := /bin/sh

CXX ?= g++

TARGET = build/tile-merge.exe

SHARED_SRC = ../../src/geo.cpp ../../src/http.cpp ../../src/img.cpp ../../src/json.cpp ../../src/merge.cpp ../../src/regiondb.cpp ../../src/task.cpp ../../src/url.cpp
OBJECTS = build/geo.obj build/http.obj build/img.obj build/json.obj build/merge.obj build/regiondb.obj build/task.obj build/url.obj build/main-merge.obj

CXXFLAGS = -std=c++17 -Wall -O2 -I../../src -c
LDFLAGS = -static-libgcc -static-libstdc++ -lws2_32 -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic

all: $(TARGET)
$(TARGET): $(OBJECTS)
	mkdir -p build
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)
	rm -f $(OBJECTS)

build/%.obj: ../../src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<

build/main-merge.obj: main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<

.PHONY: all clean
clean:
	rm -rf build
