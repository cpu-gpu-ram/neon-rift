# Desktop build (Linux). For Android see android/build.sh.
CXX      ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
RL_CFLAGS := $(shell pkg-config --cflags raylib)
RL_LIBS   := $(shell pkg-config --libs raylib) -lm

SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:src/%.cpp=build/%.o)

neon_rift: $(OBJ)
	$(CXX) $(OBJ) -o $@ $(RL_LIBS)

build/%.o: src/%.cpp $(wildcard src/*.hpp) | build
	$(CXX) $(CXXFLAGS) $(RL_CFLAGS) -c $< -o $@

build:
	mkdir -p build

run: neon_rift
	./neon_rift

# a bot plays 4 simulated minutes and saves screenshots to shots/
test: neon_rift
	./neon_rift --autotest 240 --shots shots
	./neon_rift --autotest 120 --touch --god --shots shots/touch

clean:
	rm -rf build neon_rift neon_rift_scores_test.txt shots

.PHONY: run test clean
