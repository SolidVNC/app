// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import UIKit

/// Changes the keys of a real keyboard to those of the remote computer.
@MainActor
final class HardwareKeys {
    /// The keys without a character, with their names for `RemoteSession.key(_:name:down:)`.
    private static let names: [UIKeyboardHIDUsage: String] = {
        var names: [UIKeyboardHIDUsage: String] = [
            .keyboardReturnOrEnter: "enter", .keypadEnter: "enter", .keyboardTab: "tab", .keyboardEscape: "esc",
            .keyboardSpacebar: "space", .keyboardDeleteOrBackspace: "backspace", .keyboardDeleteForward: "delete",
            .keyboardInsert: "insert", .keyboardHome: "home", .keyboardEnd: "end",
            .keyboardPageUp: "pageup", .keyboardPageDown: "pagedown",
            .keyboardLeftArrow: "left", .keyboardRightArrow: "right",
            .keyboardUpArrow: "up", .keyboardDownArrow: "down",
            .keyboardLeftShift: "shift", .keyboardRightShift: "shift",
            .keyboardLeftControl: "ctrl", .keyboardRightControl: "ctrl",
            .keyboardLeftAlt: "alt", .keyboardLeftGUI: "win", .keyboardRightGUI: "win",
            .keyboardPrintScreen: "print", .keyboardPause: "pause",
        ]
        for number in 1...12 {
            names[UIKeyboardHIDUsage(rawValue: UIKeyboardHIDUsage.keyboardF1.rawValue + number - 1)!] = "f\(number)"
        }
        return names
    }()

    /// The left Option key is the remote Alt key. The right one selects a different character on this device.
    private var altIsDown = false

    /// Send keys to the remote computer.
    /// - Parameters:
    ///   - presses: The keys.
    ///   - down: True if they go down.
    ///   - session: The connection.
    /// - Returns: The presses that are not for the remote computer.
    func send(_ presses: Set<UIPress>, down: Bool, to session: RemoteSession?) -> Set<UIPress> {
        presses.filter { press in
            guard let key = press.key, let session else { return true }
            if key.keyCode == .keyboardLeftAlt { altIsDown = down }
            return !session.key(key.keyCode.rawValue, name: name(of: key), down: down)
        }
    }

    /// Get the name or the character of a key.
    private func name(of key: UIKey) -> String {
        if let name = Self.names[key.keyCode] { return name }
        // The remote computer applies these modifiers itself.
        let remote = altIsDown || !key.modifierFlags.isDisjoint(with: [.control, .command])
        return remote ? key.charactersIgnoringModifiers : key.characters
    }
}

/// Receives the text of the on-screen keyboard. It is invisible.
///
/// An input method, for example for Japanese, changes its marked text until the
/// user selects a word. Thus the text goes to the remote computer only when
/// there is no marked text.
@MainActor
final class KeyboardInput: UITextView, UITextViewDelegate {
    weak var session: RemoteSession?

    /// Tells if the user wants the on-screen keyboard. Without it, iOS cannot open the keyboard again after a menu.
    private(set) var isOpen = false

    /// The user or iOS closed the keyboard, for example with the key on an iPad.
    var onClose: (() -> Void)?
    private let keys = HardwareKeys()

    /// Make the input.
    init() {
        super.init(frame: CGRect(x: 0, y: 0, width: 1, height: 1), textContainer: nil)
        delegate = self
        alpha = 0.01  // A hidden view cannot open the keyboard.
        isScrollEnabled = false
        // The remote computer has its own corrections.
        autocorrectionType = .no
        autocapitalizationType = .none
        spellCheckingType = .no
        smartQuotesType = .no
        smartDashesType = .no
        smartInsertDeleteType = .no
        accessibilityIdentifier = "keyboard-input"
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError("There is no storyboard.") }

    override var canBecomeFirstResponder: Bool { isOpen }

    /// Open or close the on-screen keyboard.
    func show(_ on: Bool) {
        isOpen = on
        if on { becomeFirstResponder() } else { resignFirstResponder() }
    }

    func textViewDidChange(_ textView: UITextView) {
        guard markedTextRange == nil, let text, !text.isEmpty else { return }
        session?.type(text)
        self.text = ""
    }

    func textViewDidEndEditing(_ textView: UITextView) {
        guard isOpen else { return }
        isOpen = false
        onClose?()
    }

    override func deleteBackward() {
        // The text goes to the remote computer immediately, thus the key is usually for the remote text.
        if hasText { super.deleteBackward() } else { session?.press("backspace") }
    }

    override func pressesBegan(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        // While a word is not complete, the keys are for the input method.
        let other = markedTextRange == nil ? keys.send(presses, down: true, to: session) : presses
        if !other.isEmpty { super.pressesBegan(other, with: event) }
    }

    override func pressesEnded(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        let other = keys.send(presses, down: false, to: session)
        if !other.isEmpty { super.pressesEnded(other, with: event) }
    }

    override func resignFirstResponder() -> Bool {
        session?.releaseKeys()
        return super.resignFirstResponder()
    }
}
