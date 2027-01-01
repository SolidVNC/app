// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import AVFAudio
import SolidVNCMobile
import UIKit

/// A question that waits for the user.
enum Question: Identifiable {
    /// Is this the correct computer? If it is dangerous, this can be an attack.
    case trust(explanation: String, dangerous: Bool)

    /// The server wants a password.
    case credentials(userName: Bool)

    /// The server asks for more data, for example for a code. The items have the
    /// question, and tell if the app must hide the answer.
    case more(text: String, items: [(text: String, secret: Bool)])

    var id: String {
        switch self {
        case .trust: return "trust"
        case .credentials: return "credentials"
        case .more(let text, _): return "more " + text
        }
    }
}

/// How the connection is protected.
struct Security {
    var method = ""
    var bits = 0
    var catchphrase = ""
    var fingerprint = ""
}

/// The buttons on the screen that change other keys.
enum KeyModifier: String, CaseIterable, Identifiable {
    case shift = "Shift", control = "Ctrl", alt = "Alt", command = "Win"

    var id: Self { self }

    /// The name in the C++ code.
    var native: sv_modifier {
        switch self {
        case .shift: return SV_SHIFT
        case .control: return SV_CONTROL
        case .alt: return SV_ALT
        case .command: return SV_SUPER
        }
    }
}

/// Receives the changes that the view must show.
@MainActor
protocol SessionView: AnyObject {
    /// The picture, its position or the mouse pointer changed.
    func pictureChanged()

    /// The mouse pointer has a new shape.
    func cursorChanged()

    /// Make a short vibration.
    func held()

    /// The connection closes. Do not use it after this call.
    func sessionCloses()
}

/// One connection to a remote computer. Call `close()` before you release it.
@MainActor
final class RemoteSession: ObservableObject {
    /// The name of a saved computer, or an address.
    let target: String

    /// The name that the remote computer gives.
    @Published private(set) var name = ""
    @Published private(set) var connected = false
    @Published private(set) var question: Question?

    /// The reason of the end, or nil while the connection operates. It is empty if the user ended it.
    @Published private(set) var ended: String?

    /// The other computer records the session.
    @Published private(set) var recorded = false

    /// The conditions of the modifier buttons: 0 for off, 1 for the next key only, and 2 for all keys.
    @Published private(set) var modifiers: [KeyModifier: Int] = [:]
    @Published private(set) var viewOnly = false

    /// The view that shows the picture.
    weak var view: SessionView?

    /// The C++ object, or nil after `close()`.
    private(set) var handle: OpaquePointer?

    private let options: ComputerOptions
    private var tick: DispatchWorkItem?

    /// Start a connection.
    /// - Parameters:
    ///   - data: The files of the app.
    ///   - target: The name of a saved computer, or an address.
    ///   - size: The size of the screen in points.
    /// - Throws: `NativeError` if the address is not correct.
    init(data: AppData, target: String, size: CGSize) throws {
        self.target = target
        options = data.find("").first { $0.name == target }?.options ?? .usual
        let callbacks = sv_callbacks(
            context: Unmanaged.passUnretained(self).toOpaque(),
            wake: { context in
                let session = Unmanaged<RemoteSession>.fromOpaque(context!).takeUnretainedValue()
                DispatchQueue.main.async { session.takeEvents() }
            },
            held: { context in
                // This call comes from sv_viewer_tick(), thus from the main thread.
                let session = Unmanaged<RemoteSession>.fromOpaque(context!).takeUnretainedValue()
                MainActor.assumeIsolated { session.view?.held() }
            })
        if options.contains(.sound) {
            // Other apps can play their sound at the same time.
            try? AVAudioSession.sharedInstance().setCategory(.playback, options: .mixWithOthers)
        }
        handle = try NativeError.result {
            sv_viewer_open(data.handle, target, Int32(size.width), Int32(size.height), callbacks, $0)
        }
        viewOnly = options.contains(.viewOnly)
    }

    /// End the connection, and release the C++ object.
    func close() {
        guard let handle else { return }
        tick?.cancel()
        view?.sessionCloses()
        self.handle = nil
        sv_viewer_close(handle)
    }

    /// The protection. It is empty until the server answers.
    var security: Security {
        guard let handle else { return Security() }
        let security = sv_viewer_security(handle)
        return Security(
            method: String(cString: security.method), bits: Int(security.bits),
            catchphrase: String(cString: security.catchphrase), fingerprint: String(cString: security.fingerprint))
    }

    /// The position of the picture.
    var layout: sv_layout { handle.map { sv_viewer_layout($0) } ?? sv_layout() }

    /// Tells if the two computers share their clipboard text.
    var sharesClipboard: Bool { options.contains(.clipboard) }

    /// Continue with the server of `Question.trust`, or stop.
    func answerTrust(_ accept: Bool) { answer { sv_viewer_answer_trust($0, accept) } }

    /// Answer `Question.credentials`.
    /// - Parameters:
    ///   - user: The user name.
    ///   - password: The password, or nil to stop.
    func signIn(user: String, password: String?) { answer { sv_viewer_sign_in($0, user, password) } }

    /// Answer `Question.more`.
    /// - Parameter answers: One answer for each question, or nil to stop.
    func answerQuestions(_ answers: [String]?) {
        answer { handle in
            guard let answers else { return sv_viewer_answer_questions(handle, nil, 0) }
            let texts = answers.map { UnsafePointer(strdup($0)) }
            defer { texts.forEach { free(UnsafeMutablePointer(mutating: $0)) } }
            sv_viewer_answer_questions(handle, texts, texts.count)
        }
    }

    /// Change the view-only mode.
    func setViewOnly(_ on: Bool) {
        guard let handle else { return }
        viewOnly = on
        sv_viewer_set_view_only(handle, on)
    }

    /// Give text to the remote clipboard.
    func sendClipboard(_ text: String) { use { sv_viewer_send_clipboard($0, text) } }

    /// Set the size of the view.
    /// - Parameters:
    ///   - size: The size in pixels.
    ///   - covered: The height at the bottom in pixels that the keyboard covers.
    ///   - scale: The pixels in one point.
    func setView(size: CGSize, covered: CGFloat, scale: CGFloat) {
        use { sv_viewer_set_view($0, Float(size.width), Float(size.height), Float(covered), Float(scale)) }
        view?.pictureChanged()
    }

    /// Select what one finger does.
    func setTrackpad(_ on: Bool) { use { sv_viewer_set_trackpad($0, on) } }

    /// Use a touch.
    /// - Parameters:
    ///   - step: The step.
    ///   - finger: The number of the finger.
    ///   - point: The position in pixels.
    ///   - time: The time since the start of the device in seconds.
    func touch(_ step: sv_touch_step, finger: Int, at point: CGPoint, time: TimeInterval) {
        use { handle in
            touchResult(sv_viewer_touch(
                handle, step, Int64(finger), Float(point.x), Float(point.y), Int64(time * 1000)))
        }
    }

    /// Use a real mouse.
    /// - Parameters:
    ///   - point: The position in pixels.
    ///   - buttons: The buttons that are down, for example `SV_LEFT_BUTTON`.
    func mouse(at point: CGPoint, buttons: Int) {
        use { sv_viewer_mouse($0, Float(point.x), Float(point.y), UInt8(buttons)) }
        view?.pictureChanged()
    }

    /// Turn the mouse wheel.
    /// - Parameter distance: The movement of the contents in pixels.
    func scroll(_ distance: CGPoint) { use { sv_viewer_scroll($0, Float(distance.x), Float(distance.y)) } }

    /// Type text.
    func type(_ text: String) { useKeys { sv_viewer_type($0, text) } }

    /// Push and release keys, for example "ctrl+alt+del".
    func press(_ keys: String) { useKeys { sv_viewer_press($0, keys) } }

    /// Go to the next condition of a modifier button.
    func toggle(_ modifier: KeyModifier) { useKeys { sv_viewer_toggle($0, modifier.native) } }

    /// Use a key of a real keyboard.
    /// - Returns: False if the key is not for the remote computer.
    func key(_ key: Int, name: String, down: Bool) -> Bool {
        handle.map { sv_viewer_key($0, Int32(key), name, down) } ?? false
    }

    /// Release all keys, because the app loses the keyboard.
    func releaseKeys() { use { sv_viewer_release_keys($0) } }

    /// Do an action if the C++ object exists.
    private func use(_ action: (OpaquePointer) -> Void) {
        if let handle { action(handle) }
    }

    /// Do an action that can change the modifier buttons.
    private func useKeys(_ action: (OpaquePointer) -> Void) {
        use { handle in
            action(handle)
            for modifier in KeyModifier.allCases {
                modifiers[modifier] = Int(sv_viewer_modifier(handle, modifier.native))
            }
        }
    }

    /// Answer the current question.
    private func answer(_ action: (OpaquePointer) -> Void) {
        question = nil
        use(action)
    }

    /// Show the result of a touch.
    /// - Parameter delay: The delay in milliseconds until the next tick, or -1.
    private func touchResult(_ delay: Int32) {
        tick?.cancel()
        tick = nil
        if delay >= 0 {
            let next = DispatchWorkItem { [weak self] in
                self?.use { handle in
                    self?.touchResult(sv_viewer_tick(handle, Int64(ProcessInfo.processInfo.systemUptime * 1000)))
                }
            }
            tick = next
            DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(Int(delay)), execute: next)
        }
        view?.pictureChanged()
    }

    /// Use all new events.
    private func takeEvents() {
        var event = sv_event()
        while let handle, sv_viewer_next_event(handle, &event) { useEvent(event) }
        view?.pictureChanged()
    }

    /// Use one event.
    private func useEvent(_ event: sv_event) {
        let text = event.text.map { String(cString: $0) } ?? ""
        switch event.kind {
        case SV_EVENT_CONNECTED: connected = true
        case SV_EVENT_TRUST: question = .trust(explanation: text, dangerous: event.value != 0)
        case SV_EVENT_CREDENTIALS: question = .credentials(userName: event.value != 0)
        case SV_EVENT_QUESTIONS:
            question = .more(text: text, items: (0..<event.question_count).map { index in
                (String(cString: event.questions[index]!), event.secret[index])
            })
        case SV_EVENT_NAME: name = text
        case SV_EVENT_CURSOR: view?.cursorChanged()
        case SV_EVENT_CLIPBOARD: UIPasteboard.general.string = text
        case SV_EVENT_RECORDING: recorded = event.value != 0
        case SV_EVENT_ENDED:
            question = nil
            connected = false
            ended = text
        default: break
        }
    }
}
