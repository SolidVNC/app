// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <cstdio>
#include <string>

#include "key_input.h"

using mobile_state = solidvnc::mobile::ModifierState;
using solidvnc::mobile::KeyInput;
using solidvnc::mobile::Modifier;

namespace {

/** Keeps the keys that go to the server, for example "+61 -61 ". */
struct Keys {
    std::string sent;
    KeyInput input{[this](std::uint32_t symbol, bool down) {
        char text[16];
        std::snprintf(text, sizeof text, "%c%x ", down ? '+' : '-', static_cast<unsigned>(symbol));
        sent += text;
    }};
};

}  // namespace

TEST_CASE("Text goes to the server as key symbols") {
    Keys keys;
    keys.input.type("aÄ€😀\n");
    CHECK(keys.sent == "+61 -61 +c4 -c4 +10020ac -10020ac +101f600 -101f600 +ff0d -ff0d ");
}

TEST_CASE("A modifier on the screen changes one key, or all keys") {
    Keys keys;
    keys.input.toggle(Modifier::Control);
    CHECK(keys.input.state(Modifier::Control) == mobile_state::Once);
    keys.input.type("Cx");  // The keyboard of the telephone makes the capital letter.
    CHECK(keys.sent == "+ffe3 +63 -63 -ffe3 +78 -78 ");
    CHECK(keys.input.state(Modifier::Control) == mobile_state::Off);

    keys.sent.clear();
    keys.input.toggle(Modifier::Alt);
    keys.input.toggle(Modifier::Alt);
    CHECK(keys.input.state(Modifier::Alt) == mobile_state::Locked);
    keys.input.press("tab");
    keys.input.press("f4");
    CHECK(keys.sent == "+ffe9 +ff09 -ff09 -ffe9 +ffe9 +ffc1 -ffc1 -ffe9 ");
    keys.input.toggle(Modifier::Alt);
    CHECK(keys.input.state(Modifier::Alt) == mobile_state::Off);
}

TEST_CASE("A key combination goes down and up in the opposite sequence") {
    Keys keys;
    CHECK(keys.input.press("ctrl+alt+del"));
    CHECK(keys.sent == "+ffe3 +ffe9 +ffff -ffff -ffe9 -ffe3 ");
    CHECK_FALSE(keys.input.press("nothing"));
}

TEST_CASE("A change of the last word sends only the difference") {
    Keys keys;
    keys.input.compose("he");
    keys.sent.clear();
    keys.input.compose("her");
    CHECK(keys.sent == "+72 -72 ");
    keys.sent.clear();
    keys.input.compose("hi");
    CHECK(keys.sent == "+ff08 -ff08 +ff08 -ff08 +69 -69 ");
    keys.input.endComposition();
    keys.sent.clear();
    keys.input.compose("a");
    CHECK(keys.sent == "+61 -61 ");
    keys.input.compose("");
    CHECK(keys.sent == "+61 -61 +ff08 -ff08 ");
}

TEST_CASE("A real key keeps its symbol until it goes up") {
    Keys keys;
    keys.input.keyDown(5, KeyInput::symbolOf("A"));
    keys.input.keyDown(5, KeyInput::symbolOf("a"));  // The user released Shift, and the key repeats.
    keys.input.keyUp(5);
    keys.input.keyUp(5);
    CHECK(keys.sent == "+41 +41 -41 ");
    keys.sent.clear();
    keys.input.keyDown(6, KeyInput::symbolOf("ctrl"));
    keys.input.releaseAll();
    keys.input.keyUp(6);
    CHECK(keys.sent == "+ffe3 -ffe3 ");
}

TEST_CASE("Each name of a key has a symbol") {
    CHECK(KeyInput::symbolOf("esc") == 0xFF1B);
    CHECK(KeyInput::symbolOf("+") == '+');
    CHECK(KeyInput::symbolOf("ß") == 0xDF);
    CHECK(KeyInput::symbolOf("") == 0);
    CHECK(KeyInput::symbolOf("a+b") == 0);
}
