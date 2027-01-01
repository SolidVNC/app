// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
import XCTest

/// Operates the app as a person does. The remote computer is the program
/// test_server on the Mac. tests/ui/run.sh starts it, and examines the input
/// that it receives.
@MainActor
final class ConnectionTest: XCTestCase {
    private let app = XCUIApplication()

    override func setUp() async throws {
        continueAfterFailure = false
        app.launch()
    }

    override func tearDown() async throws { screenshot("end") }

    /// Add computers, connect to one, and control it.
    func testConnectToSavedComputer() {
        find(app.staticTexts["No saved computers"])
        screenshot("empty")
        addComputer("Workshop", "127.0.0.1::5999", "Office")
        addComputer("Reception", "reception.example.net", "Office")
        addComputer("Living room", "living-room", "Home")
        screenshot("list")

        find(app.buttons["Workshop"]).tap()
        find(app.navigationBars["New computer"])
        screenshot("trust")
        find(app.buttons["Continue"]).tap()
        signIn()
        let picture = find(app.descendants(matching: .any)["remote-picture"])
        wait(for: [expectation(for: NSPredicate(format: "isEnabled == true"), evaluatedWith: app.buttons["Keyboard"])], timeout: 20)
        pause()
        screenshot("connected")

        // A tap in the center of the view is a click in the center of the remote screen.
        picture.tap()
        pause()
        picture.pinch(withScale: 2.5, velocity: 2)
        pause()
        screenshot("zoom")

        find(app.buttons["Keyboard"]).tap()
        find(app.buttons["Ctrl"]).tap()
        find(app.buttons["Esc"]).tap()
        app.typeText("Hé")
        pause()
        screenshot("keyboard")
        find(app.buttons["Keyboard"]).tap()
        // The row of keys shows if the app received the tap.
        XCTAssert(
            app.keyboards.firstMatch.waitForNonExistence(timeout: 20),
            "The keyboard is still open. Row of keys: \(app.buttons["Ctrl"].exists). \(app.keyboards.firstMatch.debugDescription)")

        find(app.buttons["Touch mode. Change to the trackpad"]).tap()
        find(app.buttons["Trackpad mode. Change to touch"])
        find(app.buttons["More actions"]).tap()
        find(app.buttons["Connection information"])
        screenshot("actions")
        app.buttons["Connection information"].tap()
        find(app.navigationBars["Connection information"])
        pause()
        screenshot("information")
        find(app.buttons["Close"]).tap()

        find(app.buttons["Disconnect"]).tap()
        find(app.alerts.buttons["Disconnect"]).tap()
        find(app.buttons["Workshop"])
        pause()
        screenshot("list-picture")
    }

    /// Add a computer with the form.
    private func addComputer(_ name: String, _ address: String, _ group: String) {
        find(app.buttons["Add a computer"]).tap()
        for (field, text) in [("Address", address), ("Name (optional)", name), ("Group (optional)", group)] {
            find(app.textFields[field]).tap()
            app.textFields[field].typeText(text)
        }
        if name == "Workshop" { screenshot("add") }
        app.buttons["Save"].tap()
        find(app.buttons[name])
    }

    /// Use the password of the test server.
    private func signIn() {
        let password = find(app.secureTextFields["Password"])
        if app.textFields["User name"].exists {
            app.textFields["User name"].tap()
            app.textFields["User name"].typeText("sam")
        }
        password.tap()
        password.typeText("secret")
        screenshot("sign-in")
        app.navigationBars.buttons["Sign in"].tap()
    }

    /// Wait for an element on the screen.
    @discardableResult
    private func find(_ element: XCUIElement) -> XCUIElement {
        XCTAssert(element.waitForExistence(timeout: 20), "There is no \(element) on the screen.")
        return element
    }

    /// Wait until the picture and the animations are complete.
    private func pause() { Thread.sleep(forTimeInterval: 1.5) }

    /// Keep a picture of the screen for a person.
    private func screenshot(_ name: String) {
        let attachment = XCTAttachment(screenshot: XCUIScreen.main.screenshot())
        attachment.name = name
        attachment.lifetime = .keepAlways
        add(attachment)
    }
}
