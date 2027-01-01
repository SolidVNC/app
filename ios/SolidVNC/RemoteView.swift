// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import MetalKit
import SolidVNCMobile
import SwiftUI

/// Shows the remote picture, and gives the touches and the keys to the connection.
final class RemoteView: MTKView, SessionView, UIGestureRecognizerDelegate, UIPointerInteractionDelegate {
    /// Receives the text of the on-screen keyboard.
    let keyboard = KeyboardInput()

    /// The connection to show.
    var session: RemoteSession? {
        didSet {
            guard session !== oldValue else { return }
            oldValue?.view = nil
            session?.view = self
            keyboard.session = session
            renderer?.session = session
            updateSize()
        }
    }

    /// The height at the bottom in points that the row of keys covers.
    var rowHeight: CGFloat = 0 {
        didSet { if rowHeight != oldValue { updateSize() } }
    }

    private var renderer: PictureRenderer?
    private let keys = HardwareKeys()
    private let vibration = UIImpactFeedbackGenerator(style: .medium)

    /// The height in points that the on-screen keyboard covers.
    private var keyboardHeight: CGFloat = 0
    private var lastSize = CGSize.zero

    /// Make the view.
    init() {
        let device = MTLCreateSystemDefaultDevice()
        super.init(frame: .zero, device: device)
        renderer = device.flatMap { try? PictureRenderer(device: $0) }
        delegate = renderer
        clearColor = MTLClearColor(red: 0, green: 0, blue: 0, alpha: 1)
        // Draw only after a change, to use less energy.
        isPaused = true
        enableSetNeedsDisplay = true
        isMultipleTouchEnabled = true
        isAccessibilityElement = true
        accessibilityIdentifier = "remote-picture"
        accessibilityTraits = .allowsDirectInteraction
        addSubview(keyboard)
        addMouse()
        NotificationCenter.default.addObserver(
            self, selector: #selector(keyboardMoves), name: UIResponder.keyboardWillChangeFrameNotification, object: nil)
        NotificationCenter.default.addObserver(
            self, selector: #selector(appStops), name: UIApplication.willResignActiveNotification, object: nil)
    }

    @available(*, unavailable)
    required init(coder: NSCoder) { fatalError("There is no storyboard.") }

    // MARK: SessionView

    func pictureChanged() { setNeedsDisplay() }

    func cursorChanged() {
        renderer?.updateCursor()
        setNeedsDisplay()
    }

    func held() { vibration.impactOccurred() }

    func sessionCloses() { session = nil }

    // MARK: Size

    override func layoutSubviews() {
        super.layoutSubviews()
        if bounds.size != lastSize { updateSize() }
    }

    /// Give the size to the connection.
    private func updateSize() {
        guard bounds.width > 0, bounds.height > 0 else { return }
        lastSize = bounds.size
        session?.setView(
            size: bounds.size.applying(pixels), covered: (keyboardHeight + rowHeight) * contentScaleFactor,
            scale: contentScaleFactor)
    }

    /// Changes points to pixels.
    private var pixels: CGAffineTransform { CGAffineTransform(scaleX: contentScaleFactor, y: contentScaleFactor) }

    /// The on-screen keyboard opens, closes or changes its size.
    @objc private func keyboardMoves(_ notification: Notification) {
        guard let window, let end = notification.userInfo?[UIResponder.keyboardFrameEndUserInfoKey] as? CGRect
        else { return }
        let frame = convert(window.convert(end, from: window.screen.coordinateSpace), from: window)
        // A floating keyboard on an iPad does not touch the bottom.
        let covered = frame.maxY >= bounds.maxY - 1 ? max(0, bounds.maxY - frame.minY) : 0
        if covered != keyboardHeight {
            keyboardHeight = covered
            updateSize()
        }
    }

    // MARK: Touches

    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) { use(touches, SV_TOUCH_DOWN, event) }

    override func touchesMoved(_ touches: Set<UITouch>, with event: UIEvent?) { use(touches, SV_TOUCH_MOVE, event) }

    override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent?) { use(touches, SV_TOUCH_UP, event) }

    override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent?) { use(touches, SV_TOUCH_CANCEL, event) }

    /// Give touches to the connection.
    /// - Parameters:
    ///   - touches: The touches that changed.
    ///   - step: What they do.
    ///   - event: The event, which has the buttons of a mouse.
    private func use(_ touches: Set<UITouch>, _ step: sv_touch_step, _ event: UIEvent?) {
        for touch in touches {
            let point = touch.location(in: self).applying(pixels)
            if touch.type == .indirectPointer {
                let up = step == SV_TOUCH_UP || step == SV_TOUCH_CANCEL
                session?.mouse(at: point, buttons: up ? 0 : remoteButtons(event?.buttonMask ?? .primary))
            } else {
                session?.touch(step, finger: touch.hash, at: point, time: touch.timestamp)
            }
        }
    }

    // MARK: Mouse

    /// Add the parts that a mouse or a trackpad needs in addition to the touches.
    private func addMouse() {
        addGestureRecognizer(UIHoverGestureRecognizer(target: self, action: #selector(hover)))
        let wheel = UIPanGestureRecognizer(target: self, action: #selector(turnWheel))
        wheel.allowedScrollTypesMask = .all
        wheel.allowedTouchTypes = []
        addGestureRecognizer(wheel)
        // The app draws the mouse pointer of the remote computer.
        addInteraction(UIPointerInteraction(delegate: self))
    }

    /// The mouse moves without a button.
    @objc private func hover(_ gesture: UIHoverGestureRecognizer) {
        if gesture.state == .changed { session?.mouse(at: gesture.location(in: self).applying(pixels), buttons: 0) }
    }

    /// The wheel of the mouse turns.
    @objc private func turnWheel(_ gesture: UIPanGestureRecognizer) {
        session?.scroll(gesture.translation(in: self).applying(pixels))
        gesture.setTranslation(.zero, in: self)
    }

    func pointerInteraction(_ interaction: UIPointerInteraction, styleFor region: UIPointerRegion) -> UIPointerStyle? {
        .hidden()
    }

    /// Change the mouse buttons of iOS to those of the C++ code.
    private func remoteButtons(_ buttons: UIEvent.ButtonMask) -> Int {
        var result = 0
        if buttons.contains(.primary) { result |= Int(SV_LEFT_BUTTON) }
        if buttons.contains(.secondary) { result |= Int(SV_RIGHT_BUTTON) }
        if buttons.contains(.button(3)) { result |= Int(SV_MIDDLE_BUTTON) }
        return result
    }

    // MARK: Keyboard

    /// Without the on-screen keyboard, this view receives the keys of a real keyboard.
    override var canBecomeFirstResponder: Bool { true }

    override func didMoveToWindow() {
        super.didMoveToWindow()
        if window != nil { becomeFirstResponder() }
    }

    /// Open or close the on-screen keyboard.
    func showKeyboard(_ on: Bool) {
        keyboard.show(on)
        if !on { becomeFirstResponder() }
    }

    override func pressesBegan(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        let other = keys.send(presses, down: true, to: session)
        if !other.isEmpty { super.pressesBegan(other, with: event) }
    }

    override func pressesEnded(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
        let other = keys.send(presses, down: false, to: session)
        if !other.isEmpty { super.pressesEnded(other, with: event) }
    }

    /// The app goes to the background, thus it does not see when a key goes up.
    @objc private func appStops() { session?.releaseKeys() }
}

/// Puts the `RemoteView` in a SwiftUI screen.
struct RemotePicture: UIViewRepresentable {
    let session: RemoteSession
    @Binding var keyboard: Bool
    let rowHeight: CGFloat

    /// The name of the computer for a person who cannot see the picture.
    let label: String

    func makeUIView(context: Context) -> RemoteView {
        let view = RemoteView()
        view.keyboard.onClose = { keyboard = false }
        return view
    }

    func updateUIView(_ view: RemoteView, context: Context) {
        // A closed connection must not come back before the screen closes.
        if session.handle != nil { view.session = session }
        view.rowHeight = rowHeight
        view.accessibilityLabel = label
        if keyboard != view.keyboard.isOpen, view.window != nil { view.showKeyboard(keyboard) }
    }

    static func dismantleUIView(_ view: RemoteView, coordinator: ()) { view.session = nil }
}
