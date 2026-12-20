CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -pedantic

.PHONY: all clean

all: cgi-bin/hospital.exe

cgi-bin/hospital.exe: backend/main.cpp backend/Cgi.cpp backend/FileManager.cpp backend/EmailManager.cpp backend/Cgi.hpp backend/FileManager.hpp backend/EmailManager.hpp backend/Models.hpp
	mkdir -p cgi-bin
	$(CXX) $(CXXFLAGS) -Ibackend backend/main.cpp backend/Cgi.cpp backend/FileManager.cpp backend/EmailManager.cpp -o $@ -lcurl

clean:
	rm -rf cgi-bin/hospital.exe
