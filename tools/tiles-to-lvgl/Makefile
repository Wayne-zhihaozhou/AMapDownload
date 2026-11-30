CXX ?= g++
CC ?= gcc
TARGET := build/tiles-to-lvgl.exe
SRCDIR := src
BUILDDIR := .build

SOURCES := $(SRCDIR)/lvgl_converter.cpp $(SRCDIR)/png_decoder.c
OBJECTS := $(BUILDDIR)/lvgl_converter.o $(BUILDDIR)/png_decoder.o

CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
CFLAGS ?= -O2 -Wall -Wextra
LDFLAGS ?= -static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic

.PHONY: all clean

all: $(TARGET)

$(BUILDDIR):
	mkdir -p $(BUILDDIR) build

$(BUILDDIR)/lvgl_converter.o: $(SRCDIR)/lvgl_converter.cpp | $(BUILDDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILDDIR)/png_decoder.o: $(SRCDIR)/png_decoder.c | $(BUILDDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)
	rm -rf $(BUILDDIR)

clean:
	rm -rf $(BUILDDIR) build
