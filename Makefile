CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra
PYTHON  ?= python

SRC      = $(wildcard src/*.cpp)
OUT      = cat_shell

ifeq ($(OS),Windows_NT)
    OUT      := $(OUT).exe
    CXXFLAGS += -static -static-libgcc -static-libstdc++
endif

.PHONY: all clean distclean test

all: $(OUT)

$(OUT): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(OUT)

test:
	$(PYTHON) tests/smoke_test.py

clean:
	$(RM) $(OUT) cat_shell.exe

distclean: clean
	$(RM) $(OUT) cat_shell.exe *.o
