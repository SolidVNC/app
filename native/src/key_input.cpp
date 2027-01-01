// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "key_input.h"

#include <algorithm>
#include <ranges>

#include "viewer/keyboard.h"
#include "viewer/unicode.h"

namespace solidvnc::mobile {
namespace {

constexpr std::uint32_t kBackspace = 0xFF08;

/** The symbols of the modifiers, in the sequence of the Modifier values. */
constexpr std::array<std::uint32_t, 4> kModifierSymbols{viewer::keysym::kShiftLeft, viewer::keysym::kControlLeft,
                                                        viewer::keysym::kAltLeft, 0xFFEB};

}  // namespace

template <class Action>
void KeyInput::withModifiers(Action action) {
    const auto before = modifiers_;
    for (std::size_t i = 0; i < before.size(); ++i) {
        if (before[i] != ModifierState::Off) send_(kModifierSymbols[i], true);
    }
    action();
    for (std::size_t i = before.size(); i-- > 0;) {
        if (before[i] != ModifierState::Off) send_(kModifierSymbols[i], false);
        if (before[i] == ModifierState::Once) modifiers_[i] = ModifierState::Off;
    }
}

bool KeyInput::shortcut() const noexcept {
    return state(Modifier::Control) != ModifierState::Off || state(Modifier::Alt) != ModifierState::Off ||
           state(Modifier::Super) != ModifierState::Off;
}

void KeyInput::type(std::string_view text) {
    // On all phone systems, wchar_t has 32 bits. Thus each item is one character.
    for (const wchar_t item : viewer::utf8ToWide(text)) {
        auto character = static_cast<char32_t>(item);
        // The keyboard starts a sentence with a capital letter, but Ctrl+C is not Ctrl+Shift+C.
        if (shortcut() && character >= 'A' && character <= 'Z') character += 'a' - 'A';
        const std::uint32_t symbol = viewer::keysymForCharacter(character);
        withModifiers([&] {
            send_(symbol, true);
            send_(symbol, false);
        });
    }
}

void KeyInput::compose(std::string_view text) {
    std::wstring next = viewer::utf8ToWide(text);
    const auto same = static_cast<std::size_t>(std::ranges::mismatch(composed_, next).in1 - composed_.begin());
    for (std::size_t i = same; i < composed_.size(); ++i) {
        send_(kBackspace, true);
        send_(kBackspace, false);
    }
    type(viewer::wideToUtf8(std::wstring_view(next).substr(same)));
    composed_ = std::move(next);
}

bool KeyInput::press(std::string_view keys) {
    const auto symbols = viewer::parseKeys(keys);
    if (!symbols) return false;
    endComposition();
    withModifiers([&] {
        for (const std::uint32_t symbol : *symbols) send_(symbol, true);
        for (const std::uint32_t symbol : std::views::reverse(*symbols)) send_(symbol, false);
    });
    return true;
}

void KeyInput::toggle(Modifier modifier) {
    ModifierState& state = modifiers_[static_cast<std::size_t>(modifier)];
    state = state == ModifierState::Off    ? ModifierState::Once
            : state == ModifierState::Once ? ModifierState::Locked
                                           : ModifierState::Off;
}

void KeyInput::keyDown(int key, std::uint32_t symbol) {
    if (symbol == 0) return;
    endComposition();
    // The server must get the same symbol when the key goes up, also if Shift changed.
    send_(down_.try_emplace(key, symbol).first->second, true);
}

void KeyInput::keyUp(int key) {
    const auto found = down_.find(key);
    if (found == down_.end()) return;
    send_(found->second, false);
    down_.erase(found);
}

void KeyInput::releaseAll() {
    for (const auto& [key, symbol] : down_) send_(symbol, false);
    down_.clear();
    endComposition();
}

std::uint32_t KeyInput::symbolOf(std::string_view name) {
    if (name == "+") name = "plus";  // parseKeys() uses this character between the names.
    const auto symbols = viewer::parseKeys(name);
    return symbols && symbols->size() == 1 ? symbols->front() : 0;
}

}  // namespace solidvnc::mobile
