// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Measure the time that the app needs for each touch, with a synthetic pinch
// and a synthetic movement on the trackpad.
#include <chrono>
#include <cstdio>

#include "touch_control.h"

using namespace solidvnc;

namespace {

/** Counts the results, so that the compiler does not remove the code. */
struct Counter final : mobile::TouchActions {
    void sendPointer(Point position, std::uint8_t) override { sum += position.x; }
    void onHold() override {}
    long sum = 0;
};

/**
 * Measure one gesture.
 * @param name     The name of the gesture.
 * @param fingers  The number of fingers.
 * @param mode     The mode.
 */
void measure(const char* name, int fingers, mobile::TouchMode mode) {
    constexpr int kMoves = 1'000'000;
    Counter counter;
    mobile::Viewport viewport;
    viewport.setView({1170, 2532}, 0);
    viewport.setRemote({2560, 1440});
    mobile::TouchControl touch(viewport, counter);
    touch.setMode(mode);
    for (int finger = 0; finger < fingers; ++finger) touch.down(finger, {500.0F + 100.0F * static_cast<float>(finger), 900}, 0);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kMoves; ++i) {
        const float step = static_cast<float>(i % 400);
        touch.move(i % fingers, {400.0F + (i % fingers == 0 ? -step : step), 900 + step});
    }
    const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
    std::printf("%-10s %6.1f ns for each touch (%ld)\n", name, time.count() / kMoves, counter.sum % 10);
}

}  // namespace

int main() {
    measure("pan", 1, mobile::TouchMode::Direct);
    measure("trackpad", 1, mobile::TouchMode::Trackpad);
    measure("pinch", 2, mobile::TouchMode::Direct);
}
