SHELL := cmd

CXX        = cl.exe
TARGET     = build\mapdl.exe

SOURCES    = src\geo.cpp src\http.cpp src\img.cpp src\main.cpp src\merge.cpp src\provider.cpp src\task.cpp src\url.cpp
OBJECTS    = build\geo.obj build\http.obj build\img.obj build\main.obj build\merge.obj build\provider.obj build\task.obj build\url.obj

CXXFLAGS   = /std:c++17 /W3 /EHsc /O2 /Iinclude /c /utf-8
LINKFLAGS  = /SUBSYSTEM:CONSOLE

all: $(TARGET)

$(TARGET): $(OBJECTS)
	cl.exe $(OBJECTS) /link $(LINKFLAGS) /OUT:$@

build\geo.obj: src\geo.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/geo.cpp

build\http.obj: src\http.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/http.cpp

build\img.obj: src\img.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/img.cpp

build\main.obj: src\main.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/main.cpp

build\merge.obj: src\merge.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/merge.cpp

build\provider.obj: src\provider.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/provider.cpp

build\task.obj: src\task.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/task.cpp

build\url.obj: src\url.cpp
	@if not exist build mkdir build
	cl.exe $(CXXFLAGS) /Fo$@ src/url.cpp

.PHONY: all clean

clean:
	-rmdir /S /Q build
