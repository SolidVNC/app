// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import SolidVNCMobile
import SwiftUI
import UIKit

/// An error of the C++ code, with a message for a person.
struct NativeError: LocalizedError {
    let errorDescription: String?

    /// Throw an error of a C function, and release its text.
    /// - Parameter text: The text, or nil if there is no error.
    static func check(_ text: UnsafeMutablePointer<CChar>?) throws {
        guard let text else { return }
        defer { sv_free(text) }
        throw NativeError(errorDescription: String(cString: text))
    }

    /// Get the result of a C function that gives an error in its last parameter.
    /// - Parameter action: Calls the function.
    static func result<T>(_ action: (UnsafeMutablePointer<UnsafeMutablePointer<CChar>?>) -> T?) throws -> T {
        var error: UnsafeMutablePointer<CChar>?
        let result = action(&error)
        try check(error)
        guard let result else { throw NativeError(errorDescription: nil) }
        return result
    }
}

/// The settings of a saved computer.
struct ComputerOptions: OptionSet, Hashable {
    let rawValue: UInt32

    static let viewOnly = ComputerOptions(rawValue: UInt32(SV_VIEW_ONLY))
    static let clipboard = ComputerOptions(rawValue: UInt32(SV_CLIPBOARD))
    static let sound = ComputerOptions(rawValue: UInt32(SV_SOUND))
    static let require256Bit = ComputerOptions(rawValue: UInt32(SV_REQUIRE_256_BIT))
    static let preview = ComputerOptions(rawValue: UInt32(SV_PREVIEW))
    static let video = ComputerOptions(rawValue: UInt32(SV_VIDEO))
    static let usual = ComputerOptions(rawValue: UInt32(SV_DEFAULT_OPTIONS))
}

/// A saved computer.
struct Computer: Identifiable, Hashable {
    var name = ""
    var address = ""
    var group = ""
    var options = ComputerOptions.usual

    var id: String { name }
}

/// The saved computers and the other files of the app.
final class AppData {
    /// The C++ object. It exists until the app ends.
    let handle: OpaquePointer

    /// Open the files.
    /// - Parameter directory: The directory for the files.
    /// - Throws: `NativeError` if a file is damaged.
    init(directory: URL) throws {
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        handle = try NativeError.result { sv_app_open(directory.path, $0) }
    }

    /// Find saved computers.
    /// - Parameter words: The words to find. An empty text finds all of them.
    func find(_ words: String) -> [Computer] {
        (0..<sv_app_find(handle, words)).map { index in
            let computer = sv_app_computer(handle, index)
            return Computer(
                name: String(cString: computer.name), address: String(cString: computer.address),
                group: String(cString: computer.group), options: ComputerOptions(rawValue: computer.options))
        }
    }

    /// Get the last addresses that are not saved computers.
    func recent() -> [String] {
        var result: [String] = []
        while let address = sv_app_recent(handle, result.count) { result.append(String(cString: address)) }
        return result
    }

    /// Delete the last addresses.
    func clearRecent() throws { try NativeError.check(sv_app_clear_recent(handle)) }

    /// Get the name of the computer that a person wants, or the text if it is an address.
    /// - Parameter words: The text in the search box.
    func target(_ words: String) -> String {
        String(cString: sv_app_target(handle, words.trimmingCharacters(in: .whitespaces)))
    }

    /// Add or change a computer.
    /// - Parameters:
    ///   - computer: The new values.
    ///   - oldName: The name of the computer to replace, or an empty text for a new one.
    func put(_ computer: Computer, oldName: String) throws {
        let error = computer.name.withCString { name in
            computer.address.withCString { address in
                computer.group.withCString { group in
                    var values = sv_computer(
                        name: name, address: address, group: group, options: computer.options.rawValue)
                    return sv_app_put(handle, &values, oldName)
                }
            }
        }
        try NativeError.check(error)
    }

    /// Delete a computer.
    /// - Parameter name: The name.
    func remove(_ name: String) throws { try NativeError.check(sv_app_remove(handle, name)) }

    /// Get the small picture of a computer.
    /// - Parameter address: The address of the computer.
    func picture(_ address: String) -> UIImage? {
        let width = Int(SV_PICTURE_WIDTH), height = Int(SV_PICTURE_HEIGHT)
        var pixels = [UInt32](repeating: 0, count: width * height)
        guard sv_app_picture(handle, address, &pixels) else { return nil }
        let data = pixels.withUnsafeBytes { Data($0) }
        let format = CGBitmapInfo.byteOrder32Little.rawValue | CGImageAlphaInfo.noneSkipFirst.rawValue
        guard let provider = CGDataProvider(data: data as CFData),
              let image = CGImage(
                width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
                space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGBitmapInfo(rawValue: format),
                provider: provider, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
        else { return nil }
        return UIImage(cgImage: image)
    }

    /// The version of the app.
    static var version: String { String(cString: sv_version()) }

    /// The license notices of the parts that other projects made.
    static var notices: String { String(cString: sv_notices()) }

    /// Examples of addresses for a person.
    static var addressExamples: String { String(cString: sv_address_examples()) }

    /// Read a link, for example "vnc://office-pc".
    /// - Parameter link: The link.
    /// - Returns: The address.
    static func parseLink(_ link: String) throws -> String {
        let address = try NativeError.result { sv_parse_link(link, $0) }
        defer { sv_free(address) }
        return String(cString: address)
    }
}
