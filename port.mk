# Build Gens3 on SDL2, natively or for the browser with Emscripten.
#
#   make -f port.mk native     ->  build/native/gens3   (run it from the project root)
#   make -f port.mk web        ->  build/web/index.html (serve build/web over http)
#   make -f port.mk run-web    ->  build, then serve it at http://localhost:8080
#   make -f port.mk clean
#
# The original NetBeans build (SDL 1.2) is still in Makefile / nbproject.

SRC      := $(wildcard src/*.cpp)
CXXFLAGS := -std=c++11 -O2 -Wall -Wno-sign-compare -Wno-unused-variable -Wno-unused-but-set-variable

# ---- native (macOS / Linux) --------------------------------------------------
NATIVE_DIR := build/native
NATIVE_OBJ := $(patsubst src/%.cpp,$(NATIVE_DIR)/%.o,$(SRC))
UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  GL_LIBS := -framework OpenGL
else
  GL_LIBS := -lGL
endif

native: $(NATIVE_DIR)/gens3

$(NATIVE_DIR)/gens3: $(NATIVE_OBJ)
	$(CXX) $^ $(shell sdl2-config --libs) $(GL_LIBS) -o $@

$(NATIVE_DIR)/%.o: src/%.cpp src/*.h | $(NATIVE_DIR)
	$(CXX) $(CXXFLAGS) $(shell sdl2-config --cflags) -c $< -o $@

$(NATIVE_DIR):
	mkdir -p $@

# ---- web (Emscripten) ---------------------------------------------------------
WEB_DIR := build/web
EMCXX   := em++
WEB_FLAGS := -sUSE_SDL=2
WEB_LINK  := -sUSE_SDL=2 -sLEGACY_GL_EMULATION=1 -sGL_UNSAFE_OPTS=0 \
             -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB \
             --preload-file maps --preload-file textures \
             --shell-file web/shell.html
WEB_OBJ := $(patsubst src/%.cpp,$(WEB_DIR)/obj/%.o,$(SRC))

web: $(WEB_DIR)/index.html

$(WEB_DIR)/index.html: $(WEB_OBJ) web/shell.html $(wildcard maps/*) $(wildcard textures/*)
	$(EMCXX) $(WEB_OBJ) $(WEB_LINK) -o $@

$(WEB_DIR)/obj/%.o: src/%.cpp src/*.h | $(WEB_DIR)/obj
	$(EMCXX) $(CXXFLAGS) $(WEB_FLAGS) -c $< -o $@

$(WEB_DIR)/obj:
	mkdir -p $@

run-web: web
	cd $(WEB_DIR) && python3 -m http.server 8080

clean:
	rm -rf build/native build/web

.PHONY: native web run-web clean
