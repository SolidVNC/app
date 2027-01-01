// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>

#include "solidvnc/base/session.h"
#include "touch_control.h"

using namespace solidvnc;
using mobile::TouchMode;

namespace {

/**
 * A telephone with a view of 1000 x 1000 pixels. The remote picture has the
 * same size, thus the positions are the same. One unit is one pixel.
 */
class Telephone final : public mobile::TouchActions {
public:
    explicit Telephone(TouchMode mode = TouchMode::Direct) {
        viewport.setView({1000, 1000}, 0);
        viewport.setRemote({1000, 1000});
        touch.setMode(mode);
        touch.center({1000, 1000});
    }

    void sendPointer(Point position, std::uint8_t buttons) override {
        last = position;
        if (buttons == buttons_) return;
        buttons_ = buttons;
        if (buttons != 0) {
            pushed += std::to_string(buttons) + "@" + std::to_string(position.x) + "," + std::to_string(position.y) + " ";
        }
    }
    void onHold() override { ++holds; }

    /** Touch a position for a short time. */
    void tap(mobile::PointF position, std::int64_t time) {
        touch.down(1, position, time);
        touch.up(1, time + 50);
    }

    bool released() const { return buttons_ == 0; }

    mobile::Viewport viewport;
    mobile::TouchControl touch{viewport, *this};
    std::string pushed;  ///< The buttons that went down, for example "1@20,30 ".
    Point last;
    int holds = 0;

private:
    std::uint8_t buttons_ = 0;
};

}  // namespace

TEST_CASE("A tap clicks at the finger") {
    Telephone telephone;
    telephone.tap({200, 300}, 0);
    CHECK(telephone.pushed == "1@200,300 ");
    CHECK(telephone.released());
}

TEST_CASE("The two clicks of a double tap are at the same position") {
    Telephone telephone;
    telephone.tap({200, 300}, 0);
    telephone.tap({210, 295}, 200);
    CHECK(telephone.pushed == "1@200,300 1@200,300 ");
    telephone.tap({210, 295}, 2000);
    CHECK(telephone.pushed == "1@200,300 1@200,300 1@210,295 ");
}

TEST_CASE("A long touch is a click with the right button") {
    Telephone telephone;
    telephone.touch.down(1, {200, 300}, 1000);
    CHECK(telephone.touch.nextTick(1100) == 350);
    telephone.touch.tick(1300);
    CHECK(telephone.holds == 0);
    telephone.touch.tick(1450);
    CHECK(telephone.holds == 1);
    CHECK_FALSE(telephone.touch.nextTick(1450));
    telephone.touch.up(1, 1500);
    CHECK(telephone.pushed == "4@200,300 ");
}

TEST_CASE("A movement after a long touch drags with the left button") {
    Telephone telephone;
    telephone.touch.down(1, {200, 300}, 0);
    telephone.touch.tick(500);
    telephone.touch.move(1, {400, 300});
    CHECK(telephone.pushed == "1@200,300 ");
    CHECK_FALSE(telephone.released());
    telephone.touch.move(1, {500, 350});
    CHECK(telephone.last == Point{500, 350});
    SUBCASE("The user lifts the finger") { telephone.touch.up(1, 900); }
    SUBCASE("The system stops the touch") { telephone.touch.cancel(); }
    CHECK(telephone.released());
}

TEST_CASE("One finger moves a large picture and does not click") {
    Telephone telephone;
    telephone.viewport.zoom(2, {500, 500});
    telephone.touch.down(1, {200, 300}, 0);
    telephone.touch.move(1, {203, 300});  // This is too small.
    telephone.touch.move(1, {260, 280});
    CHECK(telephone.viewport.offset().x == doctest::Approx(-440));
    CHECK(telephone.viewport.offset().y == doctest::Approx(-520));
    telephone.touch.up(1, 100);
    CHECK(telephone.pushed.empty());
}

TEST_CASE("A tap with more fingers uses the other buttons") {
    Telephone telephone;
    telephone.touch.down(1, {200, 300}, 0);
    telephone.touch.down(2, {300, 300}, 20);
    SUBCASE("Two fingers") {
        telephone.touch.up(1, 100);
        telephone.touch.move(2, {305, 320});  // The last finger always moves a little.
        telephone.touch.up(2, 120);
        CHECK(telephone.pushed == "4@250,300 ");
    }
    SUBCASE("Three fingers") {
        telephone.touch.down(3, {250, 330}, 30);
        for (const int finger : {1, 2, 3}) telephone.touch.up(finger, 120);
        CHECK(telephone.pushed == "2@250,310 ");
    }
    SUBCASE("Too slow") {
        for (const int finger : {1, 2}) telephone.touch.up(finger, 900);
        CHECK(telephone.pushed.empty());
    }
}

TEST_CASE("Two fingers zoom") {
    Telephone telephone;
    telephone.touch.down(1, {400, 500}, 0);
    telephone.touch.down(2, {600, 500}, 0);
    for (int i = 1; i <= 20; ++i) {
        telephone.touch.move(1, {400.0F - 10.0F * static_cast<float>(i), 500});
        telephone.touch.move(2, {600.0F + 10.0F * static_cast<float>(i), 500});
    }
    CHECK(telephone.viewport.scale() > 2.5F);
    CHECK(telephone.viewport.toRemote({500, 500}).x == doctest::Approx(500).epsilon(0.02));
    // After the first finger goes up, the second one does nothing.
    const float x = telephone.viewport.offset().x;
    telephone.touch.up(1, 300);
    telephone.touch.move(2, {100, 100});
    telephone.touch.up(2, 400);
    CHECK(telephone.viewport.offset().x == x);
    CHECK(telephone.pushed.empty());
}

TEST_CASE("Two fingers that move together turn the wheel") {
    Telephone telephone;
    telephone.touch.down(1, {400, 500}, 0);
    telephone.touch.down(2, {500, 500}, 0);
    for (int y = 510; y <= 560; y += 10) {
        telephone.touch.move(1, {400, static_cast<float>(y)});
        telephone.touch.move(2, {500, static_cast<float>(y)});
    }
    // 60 pixels are 3 steps of 18 pixels. The contents go down, thus the wheel turns up.
    CHECK(telephone.pushed == "8@450,500 8@450,500 8@450,500 ");
}

TEST_CASE("In the trackpad mode, a movement moves the mouse pointer") {
    Telephone telephone(TouchMode::Trackpad);
    telephone.touch.down(1, {100, 100}, 0);
    telephone.touch.move(1, {150, 100});
    telephone.touch.up(1, 200);
    CHECK(telephone.last == Point{570, 500});
    CHECK(telephone.pushed.empty());
    telephone.tap({900, 900}, 1000);
    CHECK(telephone.pushed == "1@570,500 ");
    SUBCASE("The pointer stays in the picture, and the picture follows it") {
        telephone.viewport.zoom(2, {0, 0});
        telephone.touch.down(1, {100, 100}, 2000);
        for (int x = 200; x < 2000; x += 100) telephone.touch.move(1, {static_cast<float>(x), 100});
        CHECK(telephone.last.x == 999);
        CHECK(telephone.viewport.offset().x == doctest::Approx(-1000));
    }
}

TEST_CASE("A new mode releases the button") {
    Telephone telephone;
    telephone.touch.down(1, {200, 300}, 0);
    telephone.touch.tick(500);
    telephone.touch.move(1, {400, 300});
    telephone.touch.setMode(TouchMode::Trackpad);
    CHECK(telephone.released());
}

TEST_CASE("A large movement of the wheel has a limit") {
    Telephone telephone;
    telephone.touch.scroll({0, 1e6F});
    CHECK(telephone.pushed.size() < 300);
}

TEST_CASE("A real mouse uses its own buttons") {
    Telephone telephone;
    telephone.touch.mouse({50, 60}, 0);
    telephone.touch.mouse({50, 60}, kRightButton);
    telephone.touch.mouse({50, 60}, 0);
    CHECK(telephone.pushed == "4@50,60 ");
}
