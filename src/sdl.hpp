// SDL2 is used solely for the OS window and events, never for rendering.
#pragma once
#if __has_include(<SDL.h>)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#else
// Minimal SDL2 runtime ABI subset for Linux OpenGL-only builds without dev headers.
#include <cstdint>
extern "C" {
struct SDL_Window; using SDL_GLContext=void*;
union SDL_Event { uint32_t type; uint64_t align; uint8_t padding[56]; };
int SDL_Init(uint32_t); void SDL_Quit(); const char* SDL_GetError(); const char* SDL_GetPlatform();
SDL_Window* SDL_CreateWindow(const char*,int,int,int,int,uint32_t); void SDL_DestroyWindow(SDL_Window*);
int SDL_PollEvent(SDL_Event*); const uint8_t* SDL_GetKeyboardState(int*); void SDL_SetWindowTitle(SDL_Window*,const char*);
void SDL_GetWindowSize(SDL_Window*,int*,int*); const char* SDL_GetCurrentVideoDriver();
int SDL_GL_SetAttribute(int,int); SDL_GLContext SDL_GL_CreateContext(SDL_Window*); void SDL_GL_DeleteContext(SDL_GLContext); void* SDL_GL_GetProcAddress(const char*);
int SDL_GL_SetSwapInterval(int); int SDL_GL_GetSwapInterval(); void SDL_GL_SwapWindow(SDL_Window*); void SDL_GL_GetDrawableSize(SDL_Window*,int*,int*);
void SDL_SetMainReady();
}
enum {SDL_INIT_VIDEO=0x20,SDL_WINDOW_OPENGL=2,SDL_WINDOW_SHOWN=4,SDL_WINDOW_VULKAN=0x10000000,SDL_WINDOWPOS_CENTERED=0x2fff0000,SDL_QUIT=0x100,SDL_SCANCODE_ESCAPE=41,SDL_GL_RED_SIZE=0,SDL_GL_GREEN_SIZE=1,SDL_GL_BLUE_SIZE=2,SDL_GL_ALPHA_SIZE=3,SDL_GL_DOUBLEBUFFER=5,SDL_GL_DEPTH_SIZE=6,SDL_GL_CONTEXT_MAJOR_VERSION=17,SDL_GL_CONTEXT_MINOR_VERSION=18,SDL_GL_CONTEXT_PROFILE_MASK=21,SDL_GL_CONTEXT_PROFILE_CORE=1};
#endif
