// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SwiftUI

/// The app. It shows the list of computers or the connection.
@main
struct SolidVNCApp: App {
    private let model = Result { try AppModel() }

    var body: some Scene {
        WindowGroup {
            switch model {
            case .success(let model): MainView(model: model)
            case .failure(let error): Text(error.localizedDescription).padding()
            }
        }
    }
}

/// The list or the connection, and the dialogs that are possible on each screen.
private struct MainView: View {
    @ObservedObject var model: AppModel

    var body: some View {
        Group {
            if let session = model.session {
                // A new connection to the same computer needs a new screen.
                ViewerScreen(model: model, session: session).id(ObjectIdentifier(session))
            } else {
                HomeScreen(model: model)
            }
        }
        .onOpenURL(perform: model.openLink)
        .alert("Open this link?", isPresented: isSet($model.link), presenting: model.link) { address in
            Button("Connect") { model.connect(address) }
            Button("Cancel", role: .cancel) {}
        } message: { Text("A link asks SolidVNC to connect to \($0).") }
        .alert(model.error ?? "", isPresented: isSet($model.error)) { Button("Close") {} }
    }
}

/// Tells if an optional value exists. The value becomes nil when a dialog closes.
/// - Parameter value: The optional value.
@MainActor
func isSet<T>(_ value: Binding<T?>) -> Binding<Bool> {
    Binding { value.wrappedValue != nil } set: { if !$0 { value.wrappedValue = nil } }
}

/// The colors of the SolidVNC brand.
enum Brand {
    static let navy = Color(red: 0x17 / 255, green: 0x21 / 255, blue: 0x5C / 255)
    static let paleBlue = Color(red: 0xD3 / 255, green: 0xE4 / 255, blue: 1)
    static let deepCoral = Color(red: 0xE4 / 255, green: 0x53 / 255, blue: 0x2F / 255)

    /// The background for a computer without a small picture.
    static let pictureBackground = Color(uiColor: UIColor { traits in
        UIColor(traits.userInterfaceStyle == .dark ? navy : paleBlue)
    })
}
