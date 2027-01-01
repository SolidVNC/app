// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace solidvnc::mobile {

/** The keys that change other keys. */
enum class Modifier { Shift, Control, Alt, Super };

/** The condition of a modifier button on the screen. */
enum class ModifierState {
    Off,
    Once,    ///< It changes only the next key.
    Locked,  ///< It changes all keys until the user releases it.
};

/**
 * Changes the input of the on-screen keyboard and of a real keyboard to X11
 * key symbols.
 */
class KeyInput {
public:
    /** Sends one key. The parameters are the symbol, and true if the key goes down. */
    using Send = std::function<void(std::uint32_t, bool)>;

    /**
     * Make the object.
     * @param send  Receives the keys.
     */
    explicit KeyInput(Send send) : send_(std::move(send)) {}

    /**
     * Type text, with the modifiers on the screen.
     * @param text  The UTF-8 text.
     */
    void type(std::string_view text);

    /**
     * Replace the word that an input method still changes. Call it with the
     * full word after each change, and with endComposition() at the end.
     * @param text  The UTF-8 text.
     */
    void compose(std::string_view text);

    /** Keep the last word of compose(). */
    void endComposition() { composed_.clear(); }

    /**
     * Push and release a key or a combination, with the modifiers on the screen.
     * @param keys  The names, for example "f5" or "ctrl+alt+del".
     * @return False if a name is not known.
     */
    bool press(std::string_view keys);

    /**
     * Go to the next condition of a modifier: off, once, locked, and off again.
     * @param modifier  The modifier.
     */
    void toggle(Modifier modifier);

    /**
     * Get the condition of a modifier.
     * @param modifier  The modifier.
     */
    ModifierState state(Modifier modifier) const noexcept { return modifiers_[static_cast<std::size_t>(modifier)]; }

    /**
     * The user pushed a key of a real keyboard, or the key repeats.
     * @param key     The number of the key.
     * @param symbol  The key symbol. Refer to symbolOf().
     */
    void keyDown(int key, std::uint32_t symbol);

    /**
     * The user released a key of a real keyboard.
     * @param key  The number of the key.
     */
    void keyUp(int key);

    /** Release all keys. Use this function when the app loses the keyboard. */
    void releaseAll();

    /**
     * Get the symbol of a key.
     * @param name  The name, for example "esc", or one UTF-8 character.
     * @return The symbol, or 0 if the name is not known.
     */
    static std::uint32_t symbolOf(std::string_view name);

private:
    /**
     * Push the modifiers on the screen, do an action, and release them.
     * @param action  The function that sends the key.
     */
    template <class Action>
    void withModifiers(Action action);

    /** Tell if a modifier is on that makes a shortcut of a letter. */
    bool shortcut() const noexcept;

    Send send_;
    std::array<ModifierState, 4> modifiers_{};
    std::wstring composed_;
    std::map<int, std::uint32_t> down_;  ///< The symbol of each real key that is down.
};

}  // namespace solidvnc::mobile
