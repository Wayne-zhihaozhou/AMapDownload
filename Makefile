SHELL := /bin/sh

export PATH := C:/msys64/mingw64/bin;C:/msys64/usr/bin;$(PATH)

GPP_CANDIDATES := /mingw64/bin/g++.exe /mingw32/bin/g++.exe /usr/bin/g++.exe C:/msys64/mingw64/bin/g++.exe
FOUND_GPP := $(strip $(foreach c,$(GPP_CANDIDATES),$(if $(wildcard $(c)),$(firstword $(c)),)))
CXX := $(firstword $(FOUND_GPP) g++)

MK := C:/msys64/usr/bin/mkdir.exe -p
CHECK_CMD = test -f $(TARGET)

TARGET = build/mapdl.exe

SOURCES = src/geo.cpp src/http.cpp src/img.cpp src/json.cpp src/main.cpp src/merge.cpp src/regiondb.cpp src/task.cpp src/url.cpp
OBJECTS = build/geo.obj build/http.obj build/img.obj build/json.obj build/main.obj build/merge.obj build/regiondb.obj build/task.obj build/url.obj

CXXFLAGS = -std=c++17 -Wall -O2 -Isrc -c
LDFLAGS = -static-libgcc -static-libstdc++ -static-libwinpthread -lws2_32

all: $(TARGET)
$(TARGET): $(OBJECTS)
	$(MK) build
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)
	$(CHECK_CMD)

build/%.obj: src/%.cpp
	$(MK) build
	$(CXX) $(CXXFLAGS) -o $@ $<
.PHONY: all clean

clean:
	C:/msys64/usr/bin/rm.exe -rf build
