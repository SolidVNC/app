// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SwiftUI

/// The screen of a connection.
struct ViewerScreen: View {
    @ObservedObject var model: AppModel
    @ObservedObject var session: RemoteSession

    /// The windows that the user opens.
    private enum Panel: Identifiable {
        case information, gestures
        var id: Self { self }
    }

    @State private var keyboard = false
    @State private var toolbar = true
    @State private var panel: Panel?
    @State private var asksToDisconnect = false

    var body: some View {
        ZStack {
            Color.black
            RemotePicture(
                session: session, keyboard: $keyboard, rowHeight: keyboard ? KeyRow.height : 0,
                label: session.name.isEmpty ? session.target : session.name)
        }
        .ignoresSafeArea()
        .overlay { if !session.connected, session.ended == nil { progress } }
        .overlay(alignment: .top) {
            Group { if toolbar { toolbarButtons } else { showToolbar } }.darkControls()
        }
        .overlay(alignment: .bottom) {
            VStack(alignment: .leading, spacing: 0) {
                if session.recorded { recordSign }
                if keyboard { KeyRow(session: session).darkControls() }
            }
        }
        .statusBarHidden().persistentSystemOverlays(.hidden).defersSystemGestures(on: .all)
        .onAppear { UIApplication.shared.isIdleTimerDisabled = true }
        .onDisappear { UIApplication.shared.isIdleTimerDisabled = false }
        .sheet(item: $panel) { panel in
            switch panel {
            case .information: InformationView(session: session)
            case .gestures: GesturesView(trackpad: model.trackpad)
            }
        }
        .modifier(SessionDialogs(model: model, session: session))
        .alert("Disconnect from \(session.target)?", isPresented: $asksToDisconnect) {
            Button("Disconnect", role: .destructive, action: model.disconnect)
            Button("Cancel", role: .cancel) {}
        }
    }

    /// Tells if the user can control the remote computer.
    private var canControl: Bool { session.connected && !session.viewOnly }

    /// The sign that the app waits for the remote computer.
    private var progress: some View {
        VStack(spacing: 16) {
            ProgressView().tint(Brand.paleBlue).controlSize(.large)
            Text("Connecting to \(session.target)").foregroundColor(.white)
        }
    }

    /// The sign that the other computer records the session.
    private var recordSign: some View {
        Label("The other computer records this session", systemImage: "record.circle")
            .font(.footnote).foregroundColor(.white).padding(8)
            .background(Brand.deepCoral, in: Capsule()).padding(8)
    }

    /// The buttons above the remote picture.
    private var toolbarButtons: some View {
        HStack(spacing: 0) {
            Group {
                button("Keyboard", keyboard ? "keyboard.chevron.compact.down" : "keyboard") { keyboard.toggle() }
                if model.trackpad {
                    button("Trackpad mode. Change to touch", "cursorarrow.motionlines") { model.trackpad = false }
                } else {
                    button("Touch mode. Change to the trackpad", "hand.tap") { model.trackpad = true }
                }
            }
            .disabled(!canControl)
            Menu { actions } label: { toolbarImage("ellipsis.circle") }.accessibilityLabel("More actions")
            button("Hide the toolbar", "chevron.up") { toolbar = false }
            button("Disconnect", "xmark") { asksToDisconnect = true }
        }
        .padding(.horizontal, 4).background(.regularMaterial, in: Capsule()).padding(8)
    }

    /// The button for the hidden toolbar.
    private var showToolbar: some View {
        button("Show the toolbar", "chevron.down") { toolbar = true }.background(.thinMaterial, in: Circle())
    }

    /// The actions that are not frequent.
    @ViewBuilder private var actions: some View {
        Group {
            Button("Send Ctrl+Alt+Del") { session.press("ctrl+alt+del") }
            if session.sharesClipboard {
                Button("Send the clipboard text") { UIPasteboard.general.string.map(session.sendClipboard) }
            }
            Button("Type the clipboard text") { UIPasteboard.general.string.map(session.type) }
        }
        .disabled(!canControl)
        Toggle("View only", isOn: Binding { session.viewOnly } set: { on in
            session.setViewOnly(on)
            if on { keyboard = false }
        })
        Divider()
        Button("Gestures") { panel = .gestures }
        Button("Connection information") { panel = .information }
    }

    /// One button of the toolbar.
    private func button(_ label: String, _ image: String, action: @escaping () -> Void) -> some View {
        Button(action: action) { toolbarImage(image) }.accessibilityLabel(label)
    }

    /// The picture of a button, with a sufficient area for a finger.
    private func toolbarImage(_ name: String) -> some View {
        Image(systemName: name).font(.title3).frame(width: 46, height: 46).contentShape(Rectangle())
    }
}

private extension View {
    /// Use light signs on a dark background, because the area around the remote picture is black.
    func darkControls() -> some View { tint(.white).environment(\.colorScheme, .dark) }
}

/// The keys that an on-screen keyboard does not have.
private struct KeyRow: View {
    @ObservedObject var session: RemoteSession

    static let height: CGFloat = 46

    /// The labels, and the names for the C++ code.
    private static let keys: [(label: String, name: String)] = [
        ("Esc", "esc"), ("Tab", "tab"), ("←", "left"), ("↓", "down"), ("↑", "up"), ("→", "right"),
        ("Del", "delete"), ("Home", "home"), ("End", "end"), ("PgUp", "pageup"), ("PgDn", "pagedown"),
        ("Ins", "insert"),
    ] + (1...12).map { ("F\($0)", "f\($0)") }

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 4) {
                ForEach(KeyModifier.allCases) { modifier in
                    let state = session.modifiers[modifier] ?? 0
                    key(modifier.rawValue, state: state) { session.toggle(modifier) }
                        .accessibilityValue(["Off", "For the next key", "On"][state])
                }
                ForEach(Self.keys, id: \.name) { item in key(item.label, state: 0) { session.press(item.name) } }
            }
            .padding(.horizontal, 8)
        }
        .frame(height: Self.height).background(.regularMaterial)
    }

    /// One key.
    /// - Parameter state: 0 for off, 1 for the next key only, and 2 for all keys.
    private func key(_ label: String, state: Int, action: @escaping () -> Void) -> some View {
        let background: Color = [Color(.tertiarySystemFill), Brand.paleBlue.opacity(0.4), Brand.paleBlue][state]
        return Button(action: action) {
            Text(label).fontWeight(state == 0 ? .regular : .bold)
                .foregroundColor(state == 2 ? Brand.navy : .primary)
                .padding(.horizontal, 12).frame(minWidth: 44, minHeight: 36)
                .background(background, in: RoundedRectangle(cornerRadius: 8))
        }
    }
}
