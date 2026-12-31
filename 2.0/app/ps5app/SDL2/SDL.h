/* PS5 Cleanup - Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * ps5app/SDL2/SDL.h - NEU 1.4 (22.11.2026): "Mini-SDL" nur für die App (Kachel unter /data/homebrew).
 * Echtes SDL stürzt als Kachel-App beim Start ab (SIGSEGV, RIP=0 - doku/ARBEITSPLAN_1.4.md). Diese Datei bietet genau den Teil
 * von SDL2, den app.c benutzt - mit denselben Namen, Typen und Zahlenwerten wie SDL 2 -, umgesetzt auf VideoOut (Bild), ScePad
 * (Controller) und die CPU (Flächen). Die klassische ELF (Rettungsanker) linkt weiter das echte SDL und sieht diese Datei nie.
 */
#ifndef PS5APP_SDL_H
#define PS5APP_SDL_H
#include <stdint.h>
#include <stddef.h>

typedef uint8_t Uint8; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef uint64_t Uint64;
typedef int8_t Sint8; typedef int16_t Sint16; typedef int32_t Sint32; typedef int64_t Sint64;
typedef enum { SDL_FALSE = 0, SDL_TRUE = 1 } SDL_bool;

/* ---- Pixel-Formate (Zahlenwerte wie SDL 2) */
#define SDL_PIXELFORMAT_UNKNOWN   0u
#define SDL_PIXELFORMAT_ARGB8888  0x16362004u
#define SDL_PIXELFORMAT_ABGR8888  0x16762004u
#define SDL_PIXELFORMAT_RGB24     0x17101803u
#define SDL_PIXELFORMAT_RGBA32    SDL_PIXELFORMAT_ABGR8888   /* Little Endian */
typedef struct SDL_PixelFormat {
    Uint32 format; void *palette; Uint8 BitsPerPixel; Uint8 BytesPerPixel; Uint8 padding[2];
    Uint32 Rmask, Gmask, Bmask, Amask;
    Uint8 Rloss, Gloss, Bloss, Aloss;
    Uint8 Rshift, Gshift, Bshift, Ashift;
    int refcount; struct SDL_PixelFormat *next;
} SDL_PixelFormat;

typedef struct SDL_Rect { int x, y, w, h; } SDL_Rect;
typedef enum { SDL_BLENDMODE_NONE = 0, SDL_BLENDMODE_BLEND = 1 } SDL_BlendMode;
typedef struct SDL_Surface {
    Uint32 flags; SDL_PixelFormat *format; int w, h; int pitch; void *pixels;
    void *userdata; int locked; void *list_blitmap; SDL_Rect clip_rect; void *map; int refcount;
    int ps5_eigen;            /* 1 = pixels gehören der Fläche (freigeben) */
    SDL_BlendMode ps5_mischen;
} SDL_Surface;
#define SDL_MUSTLOCK(S) 0

typedef struct SDL_Window SDL_Window;
typedef struct SDL_GameController SDL_GameController;
typedef struct SDL_Joystick SDL_Joystick;
typedef Sint32 SDL_JoystickID;

/* ---- Start/Ende, Fehler, Zeit */
#define SDL_INIT_VIDEO          0x00000020u
#define SDL_INIT_GAMECONTROLLER 0x00002000u
int  SDL_Init(Uint32 flags);
void SDL_Quit(void);
const char *SDL_GetError(void);
void SDL_ClearError(void);
Uint32 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

/* ---- Fenster */
SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags);
void SDL_DestroyWindow(SDL_Window *window);
SDL_Surface *SDL_GetWindowSurface(SDL_Window *window);
int SDL_UpdateWindowSurface(SDL_Window *window);

/* ---- Flächen */
SDL_Surface *SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int w, int h, int depth, Uint32 format);
SDL_Surface *SDL_CreateRGBSurfaceWithFormatFrom(void *pixels, int w, int h, int depth, int pitch, Uint32 format);
void SDL_FreeSurface(SDL_Surface *s);
SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, const SDL_PixelFormat *fmt, Uint32 flags);
SDL_Surface *SDL_ConvertSurfaceFormat(SDL_Surface *src, Uint32 format, Uint32 flags);
int  SDL_LockSurface(SDL_Surface *s);
void SDL_UnlockSurface(SDL_Surface *s);
Uint32 SDL_MapRGB(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b);
void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *f, Uint8 *r, Uint8 *g, Uint8 *b);
int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect);
int SDL_BlitScaled(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect);
int SDL_SetSurfaceBlendMode(SDL_Surface *s, SDL_BlendMode m);
int SDL_SaveBMP(SDL_Surface *s, const char *file);

/* ---- Controller (Zahlenwerte wie SDL 2) */
typedef enum {
    SDL_CONTROLLER_BUTTON_INVALID = -1, SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK,
    SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
    SDL_CONTROLLER_BUTTON_MISC1, SDL_CONTROLLER_BUTTON_PADDLE1, SDL_CONTROLLER_BUTTON_PADDLE2, SDL_CONTROLLER_BUTTON_PADDLE3,
    SDL_CONTROLLER_BUTTON_PADDLE4, SDL_CONTROLLER_BUTTON_TOUCHPAD, SDL_CONTROLLER_BUTTON_MAX
} SDL_GameControllerButton;
typedef enum {
    SDL_CONTROLLER_AXIS_INVALID = -1, SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX,
    SDL_CONTROLLER_AXIS_RIGHTY, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_CONTROLLER_AXIS_MAX
} SDL_GameControllerAxis;
int SDL_NumJoysticks(void);
SDL_bool SDL_IsGameController(int index);
SDL_GameController *SDL_GameControllerOpen(int index);
void SDL_GameControllerClose(SDL_GameController *c);
SDL_bool SDL_GameControllerGetAttached(SDL_GameController *c);
Uint8 SDL_GameControllerGetButton(SDL_GameController *c, SDL_GameControllerButton b);
SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *c);
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j);
int SDL_GameControllerSetLED(SDL_GameController *c, Uint8 r, Uint8 g, Uint8 b);
int SDL_GameControllerRumble(SDL_GameController *c, Uint16 low, Uint16 high, Uint32 ms);   /* NEU 2.0 */

/* ---- Tastatur (nur PC-Tests in app.c; hier ohne Wirkung) */
typedef Sint32 SDL_Keycode;
#define SDLK_RETURN '\r'
#define SDLK_ESCAPE '\033'
#define SDLK_o 'o'
#define SDLK_s 's'
#define SDLK_t 't'
#define SDLK_RIGHT 0x4000004F
#define SDLK_LEFT  0x40000050
#define SDLK_DOWN  0x40000051
#define SDLK_UP    0x40000052
typedef struct SDL_Keysym { int scancode; SDL_Keycode sym; Uint16 mod; Uint32 unused; } SDL_Keysym;
void SDL_StartTextInput(void);
void SDL_StopTextInput(void);
SDL_bool SDL_IsScreenKeyboardShown(SDL_Window *w);

/* ---- Ereignisse (Zahlenwerte wie SDL 2) */
typedef enum {
    SDL_QUIT = 0x100, SDL_KEYDOWN = 0x300, SDL_KEYUP = 0x301, SDL_TEXTINPUT = 0x303,
    SDL_CONTROLLERAXISMOTION = 0x650, SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP, SDL_CONTROLLERDEVICEADDED, SDL_CONTROLLERDEVICEREMOVED
} SDL_EventType;
typedef struct { Uint32 type, timestamp, windowID; Uint8 state, repeat, padding2, padding3; SDL_Keysym keysym; } SDL_KeyboardEvent;
typedef struct { Uint32 type, timestamp, windowID; char text[32]; } SDL_TextInputEvent;
typedef struct { Uint32 type, timestamp; SDL_JoystickID which; Uint8 axis, padding1, padding2, padding3; Sint16 value; Uint16 padding4; } SDL_ControllerAxisEvent;
typedef struct { Uint32 type, timestamp; SDL_JoystickID which; Uint8 button, state, padding1, padding2; } SDL_ControllerButtonEvent;
typedef struct { Uint32 type, timestamp; Sint32 which; } SDL_ControllerDeviceEvent;
typedef union SDL_Event {
    Uint32 type; SDL_KeyboardEvent key; SDL_TextInputEvent text; SDL_ControllerAxisEvent caxis;
    SDL_ControllerButtonEvent cbutton; SDL_ControllerDeviceEvent cdevice; Uint8 padding[56];
} SDL_Event;
int SDL_PollEvent(SDL_Event *e);

/* ---- nur PS5-App: sauber beenden (aus main zurückkehren bringt diesen Startweg zum Absturz) */
void ps5app_beenden(void);
#endif
