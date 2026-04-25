.PHONY: all clean

DINKY_TARGET := ./dinky
DINKY_SRC := ./src/dinky.m
WEIRD_TARGET := ./weird
WEIRD_SRC := ./src/main.m
CC := clang
CXX := clang++
AR := llvm-ar

OBJ_DIR := ./obj
DCIMGUI_LIB := $(OBJ_DIR)/libdcimgui.a
SPINE_LIB := $(OBJ_DIR)/libspine.a

SPINE_SRCS := $(wildcard ./libs/spine-c/spine-c/src/spine/*.c)
SPINE_OBJS := $(patsubst ./libs/spine-c/spine-c/src/spine/%.c,$(OBJ_DIR)/spine_%.o,$(SPINE_SRCS))

DCIMGUI_SRCS := \
    ./libs/dcimgui/src-docking/cimgui.cpp \
    ./libs/dcimgui/src-docking/cimgui_internal.cpp \
    ./libs/dcimgui/src-docking/imgui_demo.cpp \
    ./libs/dcimgui/src-docking/imgui_draw.cpp \
    ./libs/dcimgui/src-docking/imgui_tables.cpp \
    ./libs/dcimgui/src-docking/imgui_widgets.cpp \
    ./libs/dcimgui/src-docking/imgui.cpp

DCIMGUI_OBJS := \
    $(OBJ_DIR)/cimgui.o \
    $(OBJ_DIR)/cimgui_internal.o \
    $(OBJ_DIR)/imgui_demo.o \
    $(OBJ_DIR)/imgui_draw.o \
    $(OBJ_DIR)/imgui_tables.o \
    $(OBJ_DIR)/imgui_widgets.o \
    $(OBJ_DIR)/imgui.o

CFLAGS := -g -fsanitize=address -DSOKOL_METAL
INCLUDES := -I./libs/pico-match \
    -I./libs/stb \
    -I./libs/sokol \
    -I./libs/sokol/util \
    -I./libs/spine-c/spine-c/include
LIBS := $(DCIMGUI_LIB) $(SPINE_LIB) -lc++
FRAMEWORKS := -framework Foundation \
    -framework AudioToolbox \
    -framework AVFoundation \
    -framework Metal \
    -framework MetalKit \
    -framework QuartzCore \
    -framework Cocoa

all: $(DINKY_TARGET) $(WEIRD_TARGET)

$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)

$(OBJ_DIR)/%.o: ./libs/dcimgui/src-docking/%.cpp | $(OBJ_DIR)
	$(CXX) -c $< -o $@

$(OBJ_DIR)/spine_%.o: ./libs/spine-c/spine-c/src/spine/%.c | $(OBJ_DIR)
	$(CC) -c $< $(CFLAGS) $(INCLUDES) -o $@

$(DCIMGUI_LIB): $(DCIMGUI_OBJS)
	$(AR) rc $@ $^

$(SPINE_LIB): $(SPINE_OBJS)
	$(AR) rcs $@ $^

$(DINKY_TARGET): $(DINKY_SRC) $(DCIMGUI_LIB) $(SPINE_LIB)
	$(CC) $(DINKY_SRC) $(CFLAGS) $(INCLUDES) $(LIBS) -o $(DINKY_TARGET) $(FRAMEWORKS)


$(WEIRD_TARGET): $(WEIRD_SRC) $(DCIMGUI_LIB) $(SPINE_LIB)
	$(CC) $(WEIRD_SRC) $(CFLAGS) $(INCLUDES) $(LIBS) -o $(WEIRD_TARGET) $(FRAMEWORKS)

clean_dinky:
	rm -f $(DINKY_TARGET)

clean_weird:
	rm -f $(WEIRD_TARGET)

clean_libs:
	rm -f $(DCIMGUI_LIB) $(SPINE_LIB)

clean:
	rm -f $(DINKY_TARGET) $(WEIRD_TARGET) $(DCIMGUI_LIB) $(SPINE_LIB) $(DCIMGUI_OBJS) $(SPINE_OBJS)