CXX      := g++
CC       := gcc
TARGET   := game

# Headers (Model.h, Shader.h, window.h, glad, etc.) live in src/include
CXXFLAGS := -std=c++17 -Wall -Wextra -g -Isrc/include \
            $(shell pkg-config --cflags sdl2 assimp)
CFLAGS   := -Wall -g -Isrc/include

# Libraries: SDL2, SDL2_gfx (for SDL2_gfx_Primitives.h), Assimp, OpenGL
LDFLAGS  := $(shell pkg-config --libs sdl2 assimp) -lSDL2_gfx -lGL -ldl -lm

CPP_SRCS := $(wildcard src/*.cpp)
C_SRCS   := $(wildcard src/include/*.c)   # glad's gl.c
OBJS     := $(CPP_SRCS:.cpp=.o) $(C_SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all run clean
