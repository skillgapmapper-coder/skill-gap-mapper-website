CXX ?= g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Iinclude
ifeq ($(OS),Windows_NT)
WEB_LIBS = -lws2_32
WEB_EXE = skillgap_web.exe
else
WEB_LIBS =
WEB_EXE = skillgap_web
endif

.PHONY: all run test web clean
all: skillgap run_tests

skillgap: src/main.cpp $(wildcard include/*.hpp)
	$(CXX) $(CXXFLAGS) src/main.cpp -o skillgap

run_tests: tests/tests.cpp $(wildcard include/*.hpp)
	$(CXX) $(CXXFLAGS) tests/tests.cpp -o run_tests

web: src/web_server.cpp $(wildcard include/*.hpp)
	$(CXX) $(CXXFLAGS) src/web_server.cpp -o $(WEB_EXE) $(WEB_LIBS)

run: skillgap
	./skillgap data

test: run_tests
	./run_tests

clean:
	rm -f skillgap run_tests skillgap_web skillgap_web.exe
	rm -rf out
