// SPDX-License-Identifier: GPL-3.0-or-later
#include "arcade_host.h"

#include "arcade_config.h"
#include "display.h"
#include "game.h"
#include "input.h"
#include "gfx.h"
#include "platform.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace
{
bool s_initialized = false;
uint16_t* s_output = nullptr;
bool s_heldLeft = false;
bool s_heldRight = false;
float s_nudgeX = 0.0f;
float s_nudgeY = 0.0f;
uint32_t s_nudgeUntil = 0;
bool s_confirmPending = false;
bool s_backPending = false;
}

DisplayStats displayStats{};

bool display_init(void) { return true; }

void display_present(const uint16_t* fb)
{
    ++displayStats.offered;
    if (!fb || !s_output) {
        ++displayStats.dropped;
        return;
    }
    const uint32_t started = micros();
    memcpy(s_output, fb, (size_t)SCR_W * (size_t)SCR_H * sizeof(uint16_t));
    displayStats.copyUs = micros() - started;
    ++displayStats.shown;
}

void input_init(void) {}

InputState input_read(void)
{
    InputState in{};
    const uint32_t now = millis();
    const bool nudging = s_nudgeUntil && (int32_t)(now - s_nudgeUntil) < 0;
    const GameState state = game_state();
    if (nudging) {
        if (state == GS_RACE || state == GS_COUNTDOWN) in.steer = s_nudgeX;
        else if (s_nudgeY != 0.0f) in.stickY = s_nudgeY;
        else in.steer = s_nudgeX;
        in.any = true;
    } else {
        s_nudgeX = s_nudgeY = 0.0f;
        s_nudgeUntil = 0;
        in.steer = (s_heldRight ? 1.0f : 0.0f) - (s_heldLeft ? 1.0f : 0.0f);
        in.any = s_heldLeft || s_heldRight;
    }
    if (s_confirmPending) {
        if (state == GS_RACE) in.start = true;
        else in.confirm = true;
        in.any = true;
        s_confirmPending = false;
    }
    if (s_backPending) {
        in.back = true;
        in.any = true;
        s_backPending = false;
    }
    return in;
}

void* plat_alloc_internal(size_t bytes)
{
    return heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void* plat_alloc_psram(size_t bytes)
{
    return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void plat_log(const char* fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    Serial.print(line);
}

void plat_report_memory(const char*) {}
void plat_init(void) {}
void plat_status(float, float, float) {}
void plat_log_iram(const char*, const void*) {}

bool plat_save(const void* data, size_t size)
{
    Preferences prefs;
    if (!prefs.begin("arcade3d", false)) return false;
    const size_t written = prefs.putBytes("save", data, size);
    prefs.end();
    return written == size;
}

bool plat_load(void* data, size_t size)
{
    Preferences prefs;
    if (!prefs.begin("arcade3d", true)) return false;
    const bool ok = prefs.getBytesLength("save") == size &&
                    prefs.getBytes("save", data, size) == size;
    prefs.end();
    return ok;
}

bool arcadeHostBegin(uint16_t* framebuffer)
{
    if (!framebuffer) return false;
    s_output = framebuffer;
    s_heldLeft = s_heldRight = false;
    s_nudgeX = s_nudgeY = 0.0f;
    s_nudgeUntil = 0;
    s_confirmPending = s_backPending = false;
    if (!s_initialized) {
        game_setup();
        if (!gfx_fb) {
            s_output = nullptr;
            return false;
        }
        s_initialized = true;
    }
    return true;
}

void arcadeHostEnd(void)
{
    arcadeHostSetSteer(false, false);
    s_output = nullptr;
}

void arcadeHostSetSteer(bool left, bool right)
{
    s_heldLeft = left;
    s_heldRight = right;
}

void arcadeHostNudge(int dx, int dy)
{
    if (dx == 0 && dy == 0) return;
    s_nudgeX = dx < 0 ? -1.0f : (dx > 0 ? 1.0f : 0.0f);
    s_nudgeY = dy < 0 ? -1.0f : (dy > 0 ? 1.0f : 0.0f);
    s_nudgeUntil = millis() + 180;
}

void arcadeHostPress(void)
{
    s_confirmPending = true;
}

void arcadeHostBack(void)
{
    s_backPending = true;
}

bool arcadeHostTick(void)
{
    if (!s_output) return false;
    game_loop();
    return true;
}

uint16_t* arcadeHostFramebuffer(void) { return s_output; }
