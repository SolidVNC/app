// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SwiftUI

/// The state of the app.
@MainActor
final class AppModel: ObservableObject {
    /// The text in the search box.
    @Published var words = "" { didSet { computers = data.find(words) } }
    @Published private(set) var computers: [Computer] = []
    @Published private(set) var recent: [String] = []
    @Published private(set) var session: RemoteSession?

    /// The address in a link that the user did not permit yet.
    @Published var link: String?

    /// An error to show.
    @Published var error: String?

    /// Tells if one finger moves the pointer. This mode stays for the next connection.
    @Published var trackpad = false { didSet { session?.setTrackpad(trackpad) } }

    private let data: AppData

    /// Open the files of the app.
    /// - Throws: `NativeError` if a file is damaged.
    init() throws {
        let support = try FileManager.default.url(
            for: .applicationSupportDirectory, in: .userDomainMask, appropriateFor: nil, create: true)
        data = try AppData(directory: support.appendingPathComponent("SolidVNC", isDirectory: true))
        refresh()
    }

    /// Save a computer.
    /// - Parameter oldName: The name of the computer to replace, or an empty text for a new one.
    /// - Returns: The error for the user, or nil.
    func save(_ computer: Computer, oldName: String) -> String? {
        let result = Result { try data.put(computer, oldName: oldName) }
        refresh()
        if case .failure(let error) = result { return error.localizedDescription }
        return nil
    }

    /// Delete a computer.
    func remove(_ computer: Computer) {
        attempt { try data.remove(computer.name) }
        refresh()
    }

    /// Delete the last addresses.
    func clearRecent() {
        attempt { try data.clearRecent() }
        refresh()
    }

    /// Get the small picture of a computer.
    func picture(_ address: String) -> UIImage? { data.picture(address) }

    /// The address for the text in the search box.
    var target: String { data.target(words) }

    /// Show the question about a link from a different app.
    func openLink(_ url: URL) { attempt { link = try AppData.parseLink(url.absoluteString) } }

    /// Connect to a computer.
    /// - Parameter target: The name of a saved computer, or an address.
    func connect(_ target: String) {
        session?.close()
        session = nil
        attempt {
            let new = try RemoteSession(data: data, target: target, size: UIScreen.main.bounds.size)
            new.setTrackpad(trackpad)
            session = new
        }
    }

    /// End the connection, and show the list.
    func disconnect() {
        session?.close()
        session = nil
        words = ""
        refresh()
    }

    /// Read the lists again.
    private func refresh() {
        computers = data.find(words)
        recent = data.recent()
    }

    /// Do an action, and show its error.
    private func attempt(_ action: () throws -> Void) {
        do { try action() } catch { self.error = error.localizedDescription }
    }
}
