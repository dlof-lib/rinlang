# rinsyn — بناء سريع بلا cmake:  make  |  make test  |  make shared
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude -Isrc -Isrc/vendor
SRC := src/rinsyn.cpp src/rinsyn_lexer.cpp src/rinsyn_semantic.cpp src/rinsyn_words.cpp
all: build/rinsyn
build/rinsyn: $(SRC) tools/rinsyn_cli.cpp src/*.h include/rinsyn/*.h
	@mkdir -p build && $(CXX) $(CXXFLAGS) $(SRC) tools/rinsyn_cli.cpp -o $@
build/librinsyn.so: $(SRC) src/rinsyn_c.cpp
	@mkdir -p build && $(CXX) $(CXXFLAGS) -fPIC -shared $(SRC) src/rinsyn_c.cpp -o $@
shared: build/librinsyn.so
build/rinsyn-lsp: $(SRC) tools/rinsyn_lsp.cpp
	@mkdir -p build && $(CXX) $(CXXFLAGS) $(SRC) tools/rinsyn_lsp.cpp -o $@
lsp: build/rinsyn-lsp
gen:
	python3 scripts/gen.py
test: all lsp shared
	python3 tests/run_tests.py
	node tests/lsp_test.js
clean:
	rm -rf build
.PHONY: all shared lsp gen test clean
