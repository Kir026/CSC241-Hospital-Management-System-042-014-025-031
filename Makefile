CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic
CPPFLAGS += -Iinclude

.PHONY: all test clean
all: build/hms

build:
	mkdir -p build

hms.exe: src/main.cpp src/HMS.cpp src/Storage.cpp src/AppointmentMenu.cpp src/RaylibApp.cpp include/HMS.hpp include/AppointmentMenu.hpp include/RaylibApp.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) -lraylib -lgdi32 -lwinmm -o $@

build/hms: src/main.cpp src/HMS.cpp src/Storage.cpp src/AppointmentMenu.cpp src/RaylibApp.cpp include/HMS.hpp include/AppointmentMenu.hpp include/RaylibApp.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) -lraylib -lgdi32 -lwinmm -o $@

build/test_hms: tests/test_hms.cpp src/HMS.cpp include/HMS.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) -o $@

build/test_level3: tests/test_level3.cpp src/HMS.cpp src/Storage.cpp include/HMS.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) -o $@

build/menu_demo: tests/menu_demo.cpp src/HMS.cpp src/AppointmentMenu.cpp include/HMS.hpp include/AppointmentMenu.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(filter %.cpp,$^) -o $@


test: build/hms build/test_hms build/test_level3
	cd build && ./test_hms && ./test_level3
	python3 tests/test_cli.py build/hms

clean:
	rm -rf build
