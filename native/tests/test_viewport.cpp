// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include "viewport.h"

using namespace solidvnc;
using mobile::Viewport;

namespace {

/** Make a viewport for a computer with 2000 x 1000 pixels and a telephone with 400 x 800 pixels. */
Viewport portrait() {
    Viewport viewport;
    viewport.setView({400, 800}, 0);
    viewport.setRemote({2000, 1000});
    return viewport;
}

}  // namespace

TEST_CASE("The full picture is in the middle at the start") {
    const Viewport viewport = portrait();
    CHECK(viewport.scale() == doctest::Approx(0.2));
    CHECK(viewport.offset().x == doctest::Approx(0));
    CHECK(viewport.offset().y == doctest::Approx(300));
    CHECK_FALSE(viewport.movable());
}

TEST_CASE("A zoom keeps the position below the fingers") {
    Viewport viewport = portrait();
    const auto before = viewport.toRemote({300, 400});
    viewport.zoom(3, {300, 400});
    const auto after = viewport.toRemote({300, 400});
    CHECK(after.x == doctest::Approx(before.x));
    CHECK(viewport.movable());
    SUBCASE("The smallest size shows the full picture") {
        viewport.zoom(0.01F, {0, 0});
        CHECK(viewport.scale() == doctest::Approx(0.2));
        CHECK(viewport.offset().y == doctest::Approx(300));
    }
    SUBCASE("The largest size has a limit") {
        viewport.zoom(1000, {0, 0});
        CHECK(viewport.scale() == doctest::Approx(4));
    }
}

TEST_CASE("The user cannot move the picture out of the view") {
    Viewport viewport = portrait();
    viewport.zoom(10, {0, 300});
    viewport.pan({10000, 10000});
    CHECK(viewport.offset().x == 0);
    CHECK(viewport.offset().y == 0);
    viewport.pan({-100000, -100000});
    CHECK(viewport.offset().x == doctest::Approx(400 - 2000 * viewport.scale()));
    CHECK(viewport.offset().y == doctest::Approx(800 - 1000 * viewport.scale()));
}

TEST_CASE("The keyboard does not change the size of the picture") {
    Viewport viewport;
    viewport.setRemote({1000, 1000});
    viewport.setView({500, 500}, 0);
    viewport.setView({500, 500}, 300);
    CHECK(viewport.scale() == doctest::Approx(0.5));
    CHECK(viewport.movable());
    viewport.reveal({500, 999});
    CHECK(viewport.offset().y == doctest::Approx(200 - 500));
}

TEST_CASE("The picture follows a rotation until the user zooms in") {
    Viewport viewport = portrait();
    viewport.setView({800, 400}, 0);
    CHECK(viewport.scale() == doctest::Approx(0.4));
    viewport.zoom(2, {0, 0});
    viewport.setView({400, 800}, 0);
    CHECK(viewport.scale() == doctest::Approx(0.8));
}

TEST_CASE("A position outside of the picture gives the nearest pixel") {
    const Viewport viewport = portrait();
    CHECK(viewport.toRemote({-50, 0}).x == 0);
    CHECK(viewport.toRemote({-50, 0}).y == 0);
    CHECK(viewport.toRemote({999, 999}).x == 1999);
    CHECK(viewport.toRemote({999, 999}).y == 999);
}

TEST_CASE("A viewport without a picture has correct numbers") {
    Viewport viewport;
    viewport.setView({400, 800}, 0);
    viewport.zoom(2, {10, 10});
    CHECK(viewport.toRemote({10, 10}).x == 0);
}
