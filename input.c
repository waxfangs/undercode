/* UNDERCODE - buttons and sticks. Taken over from Raster, where it's known to work on the Brick Pro. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "input.h"
#include "log.h"

static const char *BNAME[B_COUNT] = { "up","down","left","right","a","b","x","y",
                                      "l1","r1","l2","r2","start","select","menu" };
static int held[B_COUNT], hits[B_COUNT];
static int nintendo_labels = 1;
static int raw_btn[B_COUNT];
static int raw_l2_axis = 2, raw_r2_axis = 5, raw_lx = 0, raw_ly = 1, raw_rx = 3, raw_ry = 4;
static float stick_lx, stick_ly, stick_rx, stick_ry;
enum { SRC_NONE, SRC_BTN, SRC_HAT, SRC_AXIS };
typedef struct { int type, idx, val, base; } Src;
enum { P_LX = B_COUNT, P_LY, P_RX, P_RY, P_R3, P_L3, P_COUNT };
static const char *PNAME[P_COUNT] = { "up","down","left","right","a","b","x","y",
                                      "l1","r1","l2","r2","start","select","menu",
                                      "lx","ly","rx","ry","r3","l3" };
static Src pmap[P_COUNT];
static int pad_learned, menu_unbound;
static SDL_GameController *pad;
static SDL_Joystick *joy;

static void press(int b) { if (b < 0 || held[b]) return; held[b] = 1; hits[b]++; }
static void release(int b) { if (b >= 0) held[b] = 0; }

static void load_pad(void)
{
    FILE *f = fopen("pad.cfg", "r");
    if (!f) return;
    char line[128];
    int n = 0;
    while (fgets(line, sizeof(line), f)) {
        char name[16], type[8];
        int idx, val, base = 0;
        if (line[0] == '#' || sscanf(line, "%15s %7s %d %d %d", name, type, &idx, &val, &base) < 4) continue;
        for (int p = 0; p < P_COUNT; p++) {
            if (strcmp(name, PNAME[p])) continue;
            pmap[p].type = !strcmp(type, "btn") ? SRC_BTN : !strcmp(type, "hat") ? SRC_HAT : !strcmp(type, "axis") ? SRC_AXIS : SRC_NONE;
            pmap[p].idx = idx; pmap[p].val = val; pmap[p].base = base;
            n++;
        }
    }
    fclose(f);
    pad_learned = n > 0;
    nlog("pad.cfg: %d controls", n);
}

static int swap_label(int b)
{
    if (!nintendo_labels) return b;
    switch (b) { case B_A: return B_B; case B_B: return B_A; case B_X: return B_Y; case B_Y: return B_X; }
    return b;
}

static int key_to_btn(SDL_Keycode k)
{
    switch (k) {
    /* no letters, numbers, Enter or arrows here, unlike in Specimen: a scanner types those */
    case SDLK_MENU: case SDLK_HOME: case SDLK_AC_HOME: return B_MENU;
    }
    return -1;
}

static int cbutton_to_btn(int cb)
{
    switch (cb) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return swap_label(B_A);
    case SDL_CONTROLLER_BUTTON_B: return swap_label(B_B);
    case SDL_CONTROLLER_BUTTON_X: return swap_label(B_X);
    case SDL_CONTROLLER_BUTTON_Y: return swap_label(B_Y);
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1;
    case SDL_CONTROLLER_BUTTON_START: return B_START;
    case SDL_CONTROLLER_BUTTON_BACK: return B_SELECT;
    case SDL_CONTROLLER_BUTTON_GUIDE: return B_MENU;
    }
    return -1;
}

static int pad_menu_unbound(SDL_GameController *pad)
{
    if (SDL_GameControllerGetBindForButton(pad, SDL_CONTROLLER_BUTTON_GUIDE).bindType != SDL_CONTROLLER_BINDTYPE_NONE) return 0;
    for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) {
        SDL_GameControllerButtonBind bb = SDL_GameControllerGetBindForButton(pad, (SDL_GameControllerButton)b);
        if (bb.bindType == SDL_CONTROLLER_BINDTYPE_BUTTON && bb.value.button == raw_btn[B_MENU]) return 0;
    }
    return 1;
}

static void trigger(int b, int value)
{
    if (value > 16000 && !held[b]) press(b);
    else if (value < 8000 && held[b]) release(b);
}

static void pad_raw_event(const SDL_Event *e)
{
    if ((e->type == SDL_JOYBUTTONDOWN || e->type == SDL_JOYBUTTONUP) && pmap[B_MENU].type == SRC_NONE
        && e->jbutton.button == raw_btn[B_MENU]) {
        if (e->type == SDL_JOYBUTTONDOWN) press(B_MENU); else release(B_MENU);
    }
    for (int p = 0; p < P_COUNT; p++) {
        const Src *m = &pmap[p];
        if (e->type == SDL_JOYBUTTONDOWN || e->type == SDL_JOYBUTTONUP) {
            if (m->type != SRC_BTN || m->idx != e->jbutton.button) continue;
            if (p < B_COUNT) { if (e->type == SDL_JOYBUTTONDOWN) press(p); else release(p); }
        } else if (e->type == SDL_JOYHATMOTION) {
            if (m->type != SRC_HAT || m->idx != e->jhat.hat || p >= B_COUNT) continue;
            if (e->jhat.value & m->val) press(p); else release(p);
        } else if (e->type == SDL_JOYAXISMOTION) {
            if (m->type != SRC_AXIS || m->idx != e->jaxis.axis) continue;
            float v = (float)(e->jaxis.value - m->base) * (float)m->val / 32767.f;
            v = v < -1 ? -1 : v > 1 ? 1 : v;
            if (p == P_LX) stick_lx = v;
            else if (p == P_LY) stick_ly = v;
            else if (p == P_RX) stick_rx = v;
            else if (p == P_RY) stick_ry = v;
            else if (p < B_COUNT) { if (v > .5f) press(p); else if (v < .25f) release(p); }
        }
    }
}

void in_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_KEYDOWN: if (!e->key.repeat) press(key_to_btn(e->key.keysym.sym)); break;
    case SDL_KEYUP: release(key_to_btn(e->key.keysym.sym)); break;
    case SDL_CONTROLLERBUTTONDOWN: press(cbutton_to_btn(e->cbutton.button)); break;
    case SDL_CONTROLLERBUTTONUP: release(cbutton_to_btn(e->cbutton.button)); break;
    case SDL_CONTROLLERAXISMOTION:
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) trigger(B_L2, e->caxis.value);
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) trigger(B_R2, e->caxis.value);
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) stick_lx = e->caxis.value / 32767.f;
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) stick_ly = e->caxis.value / 32767.f;
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX) stick_rx = e->caxis.value / 32767.f;
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTY) stick_ry = e->caxis.value / 32767.f;
        break;
    case SDL_JOYBUTTONDOWN:
    case SDL_JOYBUTTONUP:
        if (pad) {
            if (menu_unbound && e->jbutton.button == raw_btn[B_MENU]) { if (e->type == SDL_JOYBUTTONDOWN) press(B_MENU); else release(B_MENU); }
            break;
        }
        if (pad_learned) { pad_raw_event(e); break; }
        for (int b = 0; b < B_COUNT; b++)
            if (raw_btn[b] == e->jbutton.button) { if (e->type == SDL_JOYBUTTONDOWN) press(b); else release(b); }
        break;
    case SDL_JOYHATMOTION:
        if (pad) break;
        if (pad_learned) { pad_raw_event(e); break; }
        {
            int v = e->jhat.value, m[4] = { SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT };
            for (int i = 0; i < 4; i++) { if (v & m[i]) press(B_UP + i); else release(B_UP + i); }
        }
        break;
    case SDL_JOYAXISMOTION:
        if (pad) break;
        if (!pad_learned) {
            if (e->jaxis.axis == raw_l2_axis) trigger(B_L2, e->jaxis.value);
            if (e->jaxis.axis == raw_r2_axis) trigger(B_R2, e->jaxis.value);
        }
        pad_raw_event(e);
        break;
    case SDL_JOYDEVICEADDED: if (!pad && !joy) joy = SDL_JoystickOpen(e->jdevice.which); break;
    case SDL_CONTROLLERDEVICEADDED:
        if (!pad && !pad_learned) { pad = SDL_GameControllerOpen(e->cdevice.which); if (pad && joy) { SDL_JoystickClose(joy); joy = NULL; } }
        if (pad) menu_unbound = pad_menu_unbound(pad);
        break;
    }
}

void in_start(void)
{
int def[B_COUNT] = { -1, -1, -1, -1, 1, 0, 3, 2, 4, 5, -1, -1, 7, 6, 8 };
    
    memcpy(raw_btn, def, sizeof(def));
    FILE *f = fopen("controls.cfg", "r");
    char line[200], k[32], v[100];
    while (f && fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || sscanf(line, " %31[^= ] = %99s", k, v) != 2) continue;
        if (!strcmp(k, "labels")) nintendo_labels = !strncmp(v, "nintendo", 8);
        else if (!strncmp(k, "raw_", 4)) for (int i = 0; i < B_COUNT; i++) if (!strcmp(k + 4, BNAME[i])) raw_btn[i] = atoi(v);
    }
    if (f) fclose(f);
    SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
    load_pad();
    nlog("joysticks: %d%s", SDL_NumJoysticks(), pad_learned ? " (using pad.cfg)" : "");
    for (int i = 0; i < SDL_NumJoysticks() && !pad && !joy; i++) {
        nlog("  %d: %s (mapped: %s)", i, SDL_JoystickNameForIndex(i), SDL_IsGameController(i) ? "yes" : "no");
        if (!pad_learned && SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
        else joy = SDL_JoystickOpen(i);
    }
    if (pad) menu_unbound = pad_menu_unbound(pad);
    if (!pad_learned) { pmap[P_LX] = (Src){ SRC_AXIS, raw_lx, 1, 0 }; pmap[P_LY] = (Src){ SRC_AXIS, raw_ly, 1, 0 }; pmap[P_RX] = (Src){ SRC_AXIS, raw_rx, 1, 0 }; pmap[P_RY] = (Src){ SRC_AXIS, raw_ry, 1, 0 }; }
}

int in_pressed(int b) { if (!hits[b]) return 0; hits[b]--; return 1; }
int in_held(int b) { return held[b]; }

void in_stick(int right, float *x, float *y)
{
    float sx = right ? stick_rx : stick_lx, sy = right ? stick_ry : stick_ly, m = sqrtf(sx * sx + sy * sy), dz = .16f;
    if (m < dz) { *x = *y = 0; return; }
    float k = (m - dz) / (1 - dz); if (k > 1) k = 1;
    *x = sx / m * k * k; *y = sy / m * k * k;
}

void in_stop(void)
{
    if (pad) SDL_GameControllerClose(pad);
    if (joy) SDL_JoystickClose(joy);
}
