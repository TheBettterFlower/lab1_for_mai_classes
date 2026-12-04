CXX = clang++
CXXFLAGS ?= -O2
SOURCES = $(wildcard src/*.cpp)
HEADERS = $(wildcard include/*.hpp)

.PHONY: all clean
all: build/raster_lab

build/raster_lab: $(SOURCES) $(HEADERS) Makefile
	@mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Werror -pedantic -Iinclude $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	$(RM) build/raster_lab
