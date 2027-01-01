// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry
import androidx.test.runner.lifecycle.Stage
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import java.io.File
import org.junit.After
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith

/**
 * Operates the app as a person does. The remote computer is the program
 * test_server on the computer that runs the emulator. tests/ui/run.sh starts
 * it, and examines the input that it receives.
 */
@RunWith(AndroidJUnit4::class)
class ConnectionTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val device = UiDevice.getInstance(instrumentation)
    private val context = instrumentation.targetContext
    private val pictures = File(context.filesDir, "screenshots").apply { mkdirs() }

    @Before
    fun start() = launch(context.packageManager.getLaunchIntentForPackage(context.packageName)!!)

    @After
    fun stop() = screenshot("end")

    @Test
    fun connectToSavedComputer() {
        find(By.text("No saved computers"))
        screenshot("empty")
        addComputer("Workshop", "$SERVER_HOST::$SERVER_PORT", "Office")
        addComputer("Reception", "reception.example.net", "Office")
        addComputer("Living room", "living-room", "Home")
        screenshot("list")

        find(By.text("Workshop")).click()
        permitLocalNetwork()
        find(By.text("Is this the correct computer?"))
        screenshot("trust")
        find(By.text("Continue")).click()
        signIn()
        val picture = find(By.desc("Test computer"))
        find(By.desc("Keyboard").enabled(true))
        pause()
        screenshot("connected")

        // A tap in the center of the view is a click in the center of the remote screen.
        device.click(picture.visibleBounds.centerX(), picture.visibleBounds.centerY())
        pause()
        picture.pinchOpen(0.6f)
        pause()
        screenshot("zoom")

        find(By.desc("Keyboard")).click()
        find(By.text("Ctrl")).click()
        find(By.text("Esc")).click()
        typeWithInputMethod("Hé")
        pause()
        screenshot("keyboard")
        find(By.desc("Keyboard")).click()

        find(By.desc("Touch mode. Change to the trackpad")).click()
        find(By.desc("Trackpad mode. Change to touch"))
        find(By.desc("More actions")).click()
        val information = find(By.text("Connection information"))
        screenshot("actions")
        information.click()
        find(By.textStartsWith("Encrypted connection"))
        screenshot("information")
        find(By.text("Close")).click()

        find(By.desc("Disconnect")).click()
        find(By.text("Disconnect").clazz("android.widget.TextView")).click()
        find(By.text("Workshop"))
        pause()
        screenshot("list-picture")
    }

    @Test
    fun askBeforeLink() {
        launch(Intent(Intent.ACTION_VIEW, Uri.parse("vnc://office-pc:1")).setPackage(context.packageName))
        find(By.text("Open this link?"))
        screenshot("link")
        find(By.text("Cancel")).click()
        find(By.textContains("Type an address"))
    }

    /** Add a computer with the dialog. */
    private fun addComputer(name: String, address: String, group: String) {
        find(By.desc("Add a computer")).click()
        find(By.text("Save"))
        val boxes = device.findObjects(By.clazz("android.widget.EditText")).takeLast(3)
        boxes.zip(listOf(address, name, group)).forEach { (box, text) -> box.text = text }
        if (name == "Workshop") {
            pause()
            screenshot("add")
        }
        find(By.text("Save")).click()
        find(By.text(name))
    }

    /** Use the password of the test server. */
    private fun signIn() {
        find(By.textStartsWith("Sign in to"))
        val boxes = device.findObjects(By.clazz("android.widget.EditText"))
        if (boxes.size > 1) boxes.first().text = "sam"
        boxes.last().text = "secret"
        pause()
        screenshot("sign-in")
        find(By.text("Sign in")).click()
    }

    /** Answer the question of Android 17 about the local network. */
    private fun permitLocalNetwork() {
        device.wait(Until.findObject(By.res(java.util.regex.Pattern.compile(".*permission_allow_button"))), 3_000)?.let {
            screenshot("permission")
            it.click()
        }
    }

    /** Type a word in the way of an on-screen keyboard. */
    private fun typeWithInputMethod(text: String) = instrumentation.runOnMainSync {
        val activity = ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED).first()
        val input = remoteView(activity)!!.onCreateInputConnection(EditorInfo())
        // A keyboard shows a word while the user types it, and then completes it.
        for (length in 1..text.length) input.setComposingText(text.take(length), 1)
        input.commitText(text, 1)
    }

    /** Find the remote picture in an activity. */
    private fun remoteView(activity: Activity): RemoteView? {
        fun search(view: View): RemoteView? = when (view) {
            is RemoteView -> view
            is ViewGroup -> (0 until view.childCount).firstNotNullOfOrNull { search(view.getChildAt(it)) }
            else -> null
        }
        return search(activity.window.decorView)
    }

    /** Start the app. */
    private fun launch(intent: Intent) {
        context.startActivity(intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
        find(By.pkg(context.packageName))
    }

    /** Wait for an object on the screen. */
    private fun find(selector: BySelector): UiObject2 =
        device.wait(Until.findObject(selector), 20_000) ?: throw AssertionError("There is no $selector on the screen.")

    /** Wait until the picture and the animations are complete. */
    private fun pause() = Thread.sleep(1_500)

    /** Keep a picture of the screen for a person. */
    private fun screenshot(name: String) {
        device.waitForIdle(1_000)
        device.takeScreenshot(File(pictures, "$name.png"))
    }

    private companion object {
        /** The address of the computer that runs the emulator. */
        const val SERVER_HOST = "10.0.2.2"
        const val SERVER_PORT = 5999
    }
}
