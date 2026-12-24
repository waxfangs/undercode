#pragma once
#include <sys/stat.h>
#include <stdint.h>
typedef uint32_t Uint32; typedef uint64_t Uint64; typedef uint8_t Uint8; typedef uint16_t Uint16; typedef struct{int type;struct{int iscapture;unsigned which;}adevice;}SDL_Event; typedef struct{int x,y,w,h;}SDL_Rect; typedef struct W SDL_Window; typedef struct R SDL_Renderer; typedef struct T SDL_Texture;

enum{SDL_INIT_VIDEO=1,SDL_INIT_GAMECONTROLLER=2,SDL_INIT_JOYSTICK=4,SDL_WINDOWPOS_UNDEFINED=0,SDL_WINDOW_FULLSCREEN_DESKTOP=1,SDL_DISABLE=0,SDL_RENDERER_ACCELERATED=1,SDL_RENDERER_PRESENTVSYNC=2,SDL_RENDERER_SOFTWARE=4,SDL_PIXELFORMAT_ARGB8888=1,SDL_TEXTUREACCESS_STREAMING=1,SDL_QUIT=9,SDL_AUDIODEVICEREMOVED=10,SDL_INIT_AUDIO=16,AUDIO_F32SYS=1};
Uint64 SDL_GetPerformanceCounter(void),SDL_GetPerformanceFrequency(void); int SDL_Init(int); const char*SDL_GetError(void),*SDL_GetCurrentVideoDriver(void); SDL_Window*SDL_CreateWindow(const char*,int,int,int,int,int); int SDL_ShowCursor(int); SDL_Renderer*SDL_CreateRenderer(SDL_Window*,int,int); SDL_Texture*SDL_CreateTexture(SDL_Renderer*,int,int,int,int); int SDL_GetRendererOutputSize(SDL_Renderer*,int*,int*); int SDL_PollEvent(SDL_Event*); int SDL_UpdateTexture(SDL_Texture*,void*,void*,int),SDL_RenderClear(SDL_Renderer*),SDL_RenderCopy(SDL_Renderer*,SDL_Texture*,void*,SDL_Rect*); void SDL_RenderPresent(SDL_Renderer*),SDL_Delay(Uint32),SDL_Quit(void);

#include <string.h>
#include <stdarg.h>
typedef unsigned SDL_AudioDeviceID; typedef struct{int freq,format,channels,samples;void(*callback)(void*,Uint8*,int);}SDL_AudioSpec;
#define SDL_zero(x) memset(&(x),0,sizeof(x))
SDL_AudioDeviceID SDL_OpenAudioDevice(const char*,int,const SDL_AudioSpec*,SDL_AudioSpec*,int); void SDL_CloseAudioDevice(SDL_AudioDeviceID),SDL_PauseAudioDevice(SDL_AudioDeviceID,int),SDL_LockAudioDevice(SDL_AudioDeviceID),SDL_UnlockAudioDevice(SDL_AudioDeviceID); int SDL_InitSubSystem(int); const char*SDL_GetCurrentAudioDriver(void);
