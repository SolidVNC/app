// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SwiftUI

/// Shows the questions and the end of a connection.
struct SessionDialogs: ViewModifier {
    @ObservedObject var model: AppModel
    @ObservedObject var session: RemoteSession

    func body(content: Content) -> some View {
        content
            // The user must answer, thus the sheet closes only after the answer.
            .sheet(item: .constant(session.question)) { QuestionView(question: $0, session: session) }
            .alert(
                "The connection ended", isPresented: .constant(!(session.ended ?? "").isEmpty),
                actions: {
                    Button("Connect again") { model.connect(session.target) }
                    Button("Close", role: .cancel, action: model.disconnect)
                }, message: { Text(session.ended ?? "") })
            .onChange(of: session.ended) { if $0 == "" { model.disconnect() } }
    }
}

/// The base of the windows with a title, and a button to continue or to stop.
private struct DialogView<Content: View>: View {
    let title: String
    let confirm: String
    let onConfirm: () -> Void

    /// Nil for a window with one button only.
    var onCancel: (() -> Void)?
    @ViewBuilder let content: Content

    var body: some View {
        NavigationStack {
            Form { content }
                .navigationTitle(title).navigationBarTitleDisplayMode(.inline)
                .toolbar {
                    ToolbarItem(placement: .confirmationAction) { Button(confirm, action: onConfirm) }
                    if let onCancel {
                        ToolbarItem(placement: .cancellationAction) { Button("Cancel", action: onCancel) }
                    }
                }
        }
        .presentationDetents([.medium, .large])
        .interactiveDismissDisabled(onCancel != nil)
    }
}

/// A question of a connection.
private struct QuestionView: View {
    let question: Question
    let session: RemoteSession
    @State private var user = ""
    @State private var password = ""
    @State private var answers: [String]

    /// Make the window.
    /// - Parameters:
    ///   - question: The question.
    ///   - session: The connection.
    init(question: Question, session: RemoteSession) {
        self.question = question
        self.session = session
        var count = 0
        if case .more(_, let items) = question { count = items.count }
        _answers = State(initialValue: Array(repeating: "", count: count))
    }

    var body: some View {
        switch question {
        case .trust(let explanation, let dangerous): trust(explanation, dangerous)
        case .credentials(let userName): credentials(userName)
        case .more(let text, let items): more(text, items)
        }
    }

    /// Ask if this is the correct computer.
    private func trust(_ explanation: String, _ dangerous: Bool) -> some View {
        DialogView(
            title: dangerous ? "Warning" : "New computer", confirm: "Continue",
            onConfirm: { session.answerTrust(true) }, onCancel: { session.answerTrust(false) }
        ) {
            if dangerous {
                Label(explanation, systemImage: "exclamationmark.triangle.fill").foregroundColor(.red)
            } else {
                Text(explanation)
            }
            SecurityTexts(security: session.security)
        }
    }

    /// Give the user name and the password to the connection.
    ///
    /// iOS asks to save the password if the field still has it when the window
    /// closes. Its list does not know the different computers, thus make the
    /// field empty first.
    private func signIn() {
        let (user, password) = (user, password)
        self.password = ""
        DispatchQueue.main.async { session.signIn(user: user, password: password) }
    }

    /// Ask for the user name and the password.
    private func credentials(_ userName: Bool) -> some View {
        DialogView(
            title: "Sign in to \(session.target)", confirm: "Sign in",
            onConfirm: signIn,
            onCancel: { session.signIn(user: "", password: nil) }
        ) {
            if userName {
                TextField("User name", text: $user)
                    .autocorrectionDisabled().textInputAutocapitalization(.never)
            }
            SecureField("Password", text: $password).textContentType(.oneTimeCode)
                .onSubmit(signIn)
            EncryptionText(security: session.security)
        }
    }

    /// Ask the questions of the server. The title shows who asks, because the server selects the text.
    private func more(_ text: String, _ items: [(text: String, secret: Bool)]) -> some View {
        DialogView(
            title: "Question from \(session.target)", confirm: "Continue",
            onConfirm: { session.answerQuestions(answers) }, onCancel: { session.answerQuestions(nil) }
        ) {
            if !text.isEmpty { Text(text) }
            ForEach(items.indices, id: \.self) { index in
                if items[index].secret {
                    SecureField(items[index].text, text: $answers[index])
                } else {
                    TextField(items[index].text, text: $answers[index])
                }
            }
        }
    }
}

/// Shows if other people can read the data.
private struct EncryptionText: View {
    let security: Security

    var body: some View {
        if security.bits > 0 {
            Label("Encrypted connection (\(security.bits)-bit)", systemImage: "lock.fill")
        } else {
            Label(
                "This connection is not encrypted. Other people in the network can see what you type.",
                systemImage: "lock.open.fill"
            ).foregroundColor(.red)
        }
    }
}

/// The data that two persons can compare.
private struct SecurityTexts: View {
    let security: Security

    var body: some View {
        if !security.catchphrase.isEmpty {
            Section("Catchphrase") { Text(security.catchphrase).bold().textSelection(.enabled) }
        }
        if !security.fingerprint.isEmpty {
            Section("Signature of the certificate") {
                Text(security.fingerprint).font(.footnote.monospaced()).textSelection(.enabled)
            }
        }
    }
}

/// The protection of the connection.
struct InformationView: View {
    let session: RemoteSession
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        DialogView(title: "Connection information", confirm: "Close", onConfirm: { dismiss() }) {
            Text(session.name.isEmpty ? session.target : session.name).bold()
            EncryptionText(security: session.security)
            if !session.security.method.isEmpty { Text(session.security.method) }
            SecurityTexts(security: session.security)
        }
    }
}

/// The help for the touches.
struct GesturesView: View {
    let trackpad: Bool
    @Environment(\.dismiss) private var dismiss

    /// The touches, and what they do in the two modes.
    private var gestures: [(touch: String, action: String)] {
        [
            ("Tap", "Click"),
            ("Touch and hold", "Right click"),
            ("Touch and hold, then move", "Drag"),
            ("Move one finger", trackpad ? "Move the pointer" : "Move the picture"),
            ("Move two fingers", "Scroll"),
            ("Pinch", "Zoom"),
            ("Tap with two fingers", "Right click"),
            ("Tap with three fingers", "Middle click"),
        ]
    }

    var body: some View {
        DialogView(title: "Gestures", confirm: "Close", onConfirm: { dismiss() }) {
            ForEach(gestures, id: \.touch) { LabeledContent($0.touch, value: $0.action) }
        }
    }
}
