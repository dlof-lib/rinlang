CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
test: tests/gc_test.cpp include/rin_gc.hpp
	$(CXX) $(CXXFLAGS) -fsanitize=address,undefined -o /tmp/rin_gc_test tests/gc_test.cpp
	/tmp/rin_gc_test
.PHONY: test
