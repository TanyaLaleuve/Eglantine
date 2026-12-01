// SPDX-License-Identifier: GPL-3.0-or-later
// (lossnear) THE LOSSNEAR CONSOLE'S VIRTUAL PAD. Added by the TanyaLaleuve/Eglantine fork.
//
// The Lossnear application computes what the player does - their gamepad, keyboard and mouse, translated by THEIR
// preset - and sends it through a named pipe, 250 times a second. This file only reads the pipe: all the mapping lives
// in the application. Same pipe and same frame as the Lossnear forks of Ryujinx, melonDS and ReLink (TrameManette on
// the application side), 64 little-endian bytes:
//
//   0-3   "LNMV" (0x564D4E4C)     4-5   version (1)     6-7   size (64)     8-11  frame number
//   12-15 buttons, bit N = SDL_GamepadButton N (SOUTH, EAST, WEST, NORTH, BACK, GUIDE, START, LSTICK, RSTICK,
//         LSHOULDER, RSHOULDER, UP, DOWN, LEFT, RIGHT, MISC1)
//   16-27 six int16 axes, SDL_GamepadAxis order: sticks with Y positive DOWN, triggers from 0 to 32767
//   28-39 gyroscope, three float32, rad/s, SDL frame
//   40-51 accelerometer, three float32, m/s2, SDL frame
//   52    player (0 = player 1)   53    flags        54-63 reserved
//
// It feeds the virtual gamepad engine, which every emulated controller always listens to (LoadVirtualGamepadParams).
// The buttons are POSITIONAL, as in the ReLink fork: A is the east face button, B the south one, X north, Y west - the
// Lossnear adapter's "plug" puts each Switch output where this table reads it. Units follow the SDL driver
// (sdl_driver.cpp): sticks -1..1 with Y up, gyro in turns per second, accel in g, delta in microseconds.
//
// The Select + Start (Back + Start) combination is removed: it opens the application's menu. Nothing stays pressed
// when the pipe breaks; the thread reconnects, the game never stops for it.

#include "yuzu/lossnear_pad.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <numbers>
#include <thread>

#include "common/logging/log.h"
#include "input_common/drivers/virtual_gamepad.h"
#include "input_common/main.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace Lossnear {

namespace {

using Button = InputCommon::VirtualGamepad::VirtualButton;
using Stick = InputCommon::VirtualGamepad::VirtualStick;

constexpr std::uint32_t Signature = 0x564D4E4Cu;
constexpr std::uint16_t Version = 1;
constexpr std::size_t FrameSize = 64;
constexpr int TriggerThreshold = 8000; // the one of the ReLink and Ryujinx forks
constexpr float Gravity = 9.80665f;

// SDL_GamepadButton N -> Switch button, positional (A east, B south, X north, Y west).
constexpr std::array<Button, 16> FromSdl{
    Button::ButtonB,     Button::ButtonA,     Button::ButtonY,    Button::ButtonX,
    Button::ButtonMinus, Button::ButtonHome,  Button::ButtonPlus, Button::StickL,
    Button::StickR,      Button::TriggerL,    Button::TriggerR,   Button::ButtonUp,
    Button::ButtonDown,  Button::ButtonLeft,  Button::ButtonRight, Button::ButtonCapture,
};
constexpr std::uint32_t Back = 1u << 4;
constexpr std::uint32_t Start = 1u << 6;

std::shared_ptr<InputCommon::InputSubsystem> subsystem;
std::atomic_bool started{false};
std::atomic_bool connected{false};

std::uint16_t Read16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | p[1] << 8);
}

std::uint32_t Read32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}

float ReadF32(const std::uint8_t* p) {
    const std::uint32_t u = Read32(p);
    float f;
    std::memcpy(&f, &u, sizeof f);
    return f;
}

float Axis(std::int16_t value) {
    const float f = static_cast<float>(value) / 32767.0f;
    return f < -1.0f ? -1.0f : f > 1.0f ? 1.0f : f;
}

struct State {
    std::uint32_t buttons = 0;
    bool zl = false;
    bool zr = false;
    std::chrono::steady_clock::time_point last_motion{};
};

void Apply(const std::uint8_t* frame, State& state) {
    if (frame[52] != 0) {
        return; // player 1 only for now
    }
    auto* pad = subsystem->GetVirtualGamepad();

    std::uint32_t buttons = Read32(frame + 12);
    if ((buttons & (Back | Start)) == (Back | Start)) {
        buttons &= ~(Back | Start);
    }

    std::array<std::int16_t, 6> axes{};
    for (std::size_t i = 0; i < axes.size(); ++i) {
        axes[i] = static_cast<std::int16_t>(Read16(frame + 16 + 2 * i));
    }

    for (std::size_t i = 0; i < FromSdl.size(); ++i) {
        const bool now = (buttons >> i) & 1u;
        if (now != (((state.buttons >> i) & 1u) != 0)) {
            pad->SetButtonState(0, FromSdl[i], now);
        }
    }
    state.buttons = buttons;

    const bool zl = axes[4] > TriggerThreshold;
    const bool zr = axes[5] > TriggerThreshold;
    if (zl != state.zl) {
        pad->SetButtonState(0, Button::TriggerZL, zl);
        state.zl = zl;
    }
    if (zr != state.zr) {
        pad->SetButtonState(0, Button::TriggerZR, zr);
        state.zr = zr;
    }

    pad->SetStickPosition(0, Stick::Left, Axis(axes[0]), -Axis(axes[1]));
    pad->SetStickPosition(0, Stick::Right, Axis(axes[2]), -Axis(axes[3]));

    std::array<float, 3> gyro{};
    std::array<float, 3> accel{};
    for (std::size_t i = 0; i < 3; ++i) {
        gyro[i] = ReadF32(frame + 28 + 4 * i);
        accel[i] = ReadF32(frame + 40 + 4 * i);
    }
    const auto now = std::chrono::steady_clock::now();
    const auto delta_us =
        state.last_motion.time_since_epoch().count() == 0
            ? std::uint64_t{4000}
            : static_cast<std::uint64_t>(
                  std::chrono::duration_cast<std::chrono::microseconds>(now - state.last_motion)
                      .count());
    state.last_motion = now;
    constexpr float turn = std::numbers::pi_v<float> * 2.0f;
    pad->SetMotionState(0, delta_us == 0 ? 1 : delta_us, gyro[0] / turn, -gyro[2] / turn,
                        gyro[1] / turn, -accel[0] / Gravity, accel[2] / Gravity,
                        -accel[1] / Gravity);
}

#ifdef _WIN32
void Loop(std::wstring path) {
    std::array<std::uint8_t, FrameSize * 9> buffer{};
    bool announce = true;
    for (;;) {
        HANDLE pipe = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            if (announce) {
                LOG_INFO(Frontend, "(lossnear) virtual pad: no pipe yet (error {}), waiting", error);
                announce = false;
            }
            if (error == ERROR_PIPE_BUSY) {
                WaitNamedPipeW(path.c_str(), 500);
            } else {
                Sleep(200);
            }
            continue;
        }

        announce = true;
        connected = true;
        LOG_INFO(Frontend, "(lossnear) virtual pad connected");
        State state{};
        std::size_t filled = 0;
        for (;;) {
            DWORD read = 0;
            if (!ReadFile(pipe, buffer.data() + filled, static_cast<DWORD>(buffer.size() - filled),
                          &read, nullptr) ||
                read == 0) {
                break;
            }
            filled += read;
            // Frames arrive stuck together: cut them, and resynchronise one byte at a time on anything that does
            // not start with the signature rather than reading everything after it askew.
            std::size_t start = 0;
            while (filled - start >= FrameSize) {
                const std::uint8_t* frame = buffer.data() + start;
                if (Read32(frame) == Signature && Read16(frame + 4) == Version &&
                    Read16(frame + 6) == FrameSize) {
                    Apply(frame, state);
                    start += FrameSize;
                } else {
                    ++start;
                }
            }
            std::memmove(buffer.data(), buffer.data() + start, filled - start);
            filled -= start;
        }

        CloseHandle(pipe);
        connected = false;
        subsystem->GetVirtualGamepad()->ResetControllers(); // nothing stays pressed
        LOG_INFO(Frontend, "(lossnear) virtual pad disconnected, waiting for the application again");
    }
}
#endif

} // namespace

void StartVirtualPad(std::shared_ptr<InputCommon::InputSubsystem> input, const std::string& channel) {
#ifdef _WIN32
    if (channel.empty() || !input || started.exchange(true)) {
        return;
    }
    subsystem = std::move(input);
    const std::wstring path = L"\\\\.\\pipe\\" + std::wstring(channel.begin(), channel.end());
    std::thread(Loop, path).detach();
    LOG_INFO(Frontend, "(lossnear) virtual pad: reading pipe {}", channel);
#else
    (void)input;
    (void)channel;
#endif
}

bool VirtualPadConnected() {
    return connected;
}

} // namespace Lossnear
