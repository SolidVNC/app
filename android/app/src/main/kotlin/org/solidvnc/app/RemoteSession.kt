// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

/** A question that waits for the user. */
sealed interface Question {
    /**
     * Is this the correct computer?
     * @property explanation  The sentences for the user.
     * @property dangerous    This can be an attack.
     */
    data class Trust(val explanation: String, val dangerous: Boolean) : Question

    /** The server wants a password. */
    data class Credentials(val userName: Boolean) : Question

    /**
     * The server asks for more data, for example for a code.
     * @property text    The text above the questions.
     * @property items   The questions.
     * @property secret  Tells for each question to hide the answer.
     */
    data class More(val text: String, val items: List<String>, val secret: List<Boolean>) : Question
}

/** How the connection is protected. */
data class Security(val method: String, val bits: Int, val catchphrase: String, val fingerprint: String)

/** The buttons on the screen that change other keys, in the sequence of sv_modifier. */
enum class KeyModifier(val label: String) { Shift("Shift"), Control("Ctrl"), Alt("Alt"), Super("Win") }

/** The steps of a touch, in the sequence of sv_touch_step. */
enum class TouchStep { Down, Move, Up, Cancel }

/** Receives the changes that the view must show. All calls come in the interface thread. */
interface SessionView {
    /** The picture, its position or the mouse pointer changed. */
    fun onPictureChanged()

    /** The mouse pointer has a new shape. */
    fun onCursorChanged()

    /** Make a short vibration. */
    fun onHeld()

    /** The connection closes. Do not use it after this call. */
    fun onClose()
}

/**
 * One connection to a remote computer.
 *
 * All functions are for the interface thread. The properties are states of
 * Compose, thus the screen shows each change.
 *
 * @param data       The files of the app.
 * @param target     The name of a saved computer, or an address.
 * @param width      The width of the screen in dp.
 * @param height     The height of the screen in dp.
 * @param clipboard  Receives the text from the remote clipboard.
 * @throws NativeError  The address is not correct.
 */
class RemoteSession(data: AppData, val target: String, width: Int, height: Int, private val clipboard: (String) -> Unit) {
    private val main = Handler(Looper.getMainLooper())
    private val tick = Runnable { touchResult(Native.viewerTick(handle, SystemClock.uptimeMillis())) }

    /** The address of the C++ object, or 0 after [close]. */
    internal var handle: Long = Native.viewerOpen(
        data.handle, target.encodeToByteArray(), width, height,
        object : NativeCallbacks {
            override fun onWake() {
                main.post(::takeEvents)
            }

            override fun onHeld() {
                view?.onHeld()
            }
        },
    )
        private set

    /** The view that shows the picture, or null. */
    var view: SessionView? = null

    /** The name that the remote computer gives. */
    var name by mutableStateOf("")
        private set
    var connected by mutableStateOf(false)
        private set
    var question by mutableStateOf<Question?>(null)
        private set

    /** The reason of the end, or null while the connection operates. It is empty if the user ended it. */
    var ended by mutableStateOf<String?>(null)
        private set

    /** The other computer records the session. */
    var recorded by mutableStateOf(false)
        private set

    /** The conditions of the modifier buttons: 0 for off, 1 for the next key only, and 2 for all keys. */
    var modifiers by mutableStateOf(List(KeyModifier.entries.size) { 0 })
        private set

    var viewOnly by mutableStateOf(option(Native.VIEW_ONLY))
        private set

    /** Get the protection. It is empty until the server answers. */
    val security: Security
        get() {
            if (handle == 0L) return Security("", 0, "", "")
            val (method, catchphrase, fingerprint) = Native.viewerSecurityTexts(handle).map(ByteArray::decodeToString)
            return Security(method, Native.viewerSecurityBits(handle), catchphrase, fingerprint)
        }

    /** Tell if the computer has a setting. */
    fun option(option: Int): Boolean = handle != 0L && Native.viewerOption(handle, option)

    /** End the connection, and release the C++ object. */
    fun close() {
        if (handle == 0L) return
        main.removeCallbacksAndMessages(null)
        view?.onClose()
        Native.viewerClose(handle)
        handle = 0
    }

    /** Continue with the server of a [Question.Trust], or stop. */
    fun answerTrust(accept: Boolean) = answer { Native.viewerAnswerTrust(handle, accept) }

    /**
     * Answer [Question.Credentials].
     * @param password  The password, or null to stop.
     */
    fun signIn(user: String, password: String?) =
        answer { Native.viewerSignIn(handle, user.encodeToByteArray(), password?.encodeToByteArray()) }

    /**
     * Answer [Question.More].
     * @param answers  One answer for each question, or null to stop.
     */
    fun answerQuestions(answers: List<String>?) =
        answer { Native.viewerAnswerQuestions(handle, answers?.map(String::encodeToByteArray)?.toTypedArray()) }

    /** Change the view-only mode. */
    fun changeViewOnly(on: Boolean) = use {
        viewOnly = on
        Native.viewerSetViewOnly(handle, on)
    }

    /** Give text to the remote clipboard. */
    fun sendClipboard(text: String) = use { Native.viewerSendClipboard(handle, text.encodeToByteArray()) }

    /** Get the position of the picture, in the sequence of sv_layout. */
    fun layout(result: FloatArray) = use { Native.viewerLayout(handle, result) }

    /**
     * Set the size of the view in pixels.
     * @param covered  The height at the bottom that the keyboard covers.
     * @param density  The pixels in one dp.
     */
    fun setView(width: Int, height: Int, covered: Int, density: Float) = use {
        Native.viewerSetView(handle, width.toFloat(), height.toFloat(), covered.toFloat(), density)
        view?.onPictureChanged()
    }

    /** Select what one finger does. */
    fun setTrackpad(on: Boolean) = use { Native.viewerSetTrackpad(handle, on) }

    /** Use a touch. The time is that of [SystemClock.uptimeMillis]. */
    fun touch(step: TouchStep, finger: Int, x: Float, y: Float, time: Long) =
        use { touchResult(Native.viewerTouch(handle, step.ordinal, finger, x, y, time)) }

    /** Use a real mouse. */
    fun mouse(x: Float, y: Float, buttons: Int) = use {
        Native.viewerMouse(handle, x, y, buttons)
        view?.onPictureChanged()
    }

    /** Turn the mouse wheel by a distance in pixels. */
    fun scroll(dx: Float, dy: Float) = use { Native.viewerScroll(handle, dx, dy) }

    /** Type text. */
    fun type(text: String) = useKeys { Native.viewerType(handle, text.encodeToByteArray()) }

    /** Replace the word that the keyboard still changes. */
    fun compose(text: String) = useKeys { Native.viewerCompose(handle, text.encodeToByteArray()) }

    /** Keep the last word of [compose]. */
    fun endComposition() = use { Native.viewerEndComposition(handle) }

    /** Push and release keys, for example "ctrl+alt+del". */
    fun press(keys: String) = useKeys { Native.viewerPress(handle, keys.encodeToByteArray()) }

    /** Go to the next condition of a modifier button. */
    fun toggle(modifier: KeyModifier) = useKeys { Native.viewerToggle(handle, modifier.ordinal) }

    /**
     * Use a key of a real keyboard.
     * @return False if the key is not for the remote computer.
     */
    fun key(key: Int, name: String, down: Boolean): Boolean =
        handle != 0L && Native.viewerKey(handle, key, name.encodeToByteArray(), down)

    /** Release all keys, because the app loses the keyboard. */
    fun releaseKeys() = use { Native.viewerReleaseKeys(handle) }

    /** Do an action if the C++ object exists. */
    private inline fun use(action: () -> Unit) {
        if (handle != 0L) action()
    }

    /** Do an action that can change the modifier buttons. */
    private inline fun useKeys(action: () -> Unit) = use {
        action()
        modifiers = KeyModifier.entries.map { Native.viewerModifier(handle, it.ordinal) }
    }

    /** Answer the current question. */
    private inline fun answer(action: () -> Unit) = use {
        question = null
        action()
    }

    /**
     * Show the result of a touch.
     * @param delay  The delay until the next tick, or -1.
     */
    private fun touchResult(delay: Int) {
        main.removeCallbacks(tick)
        if (delay >= 0) main.postDelayed(tick, delay.toLong())
        view?.onPictureChanged()
    }

    /** Use all new events. */
    private fun takeEvents() {
        while (handle != 0L) {
            val (numbers, text, questions, secret) = Native.viewerNextEvent(handle) ?: break
            val (kind, value) = numbers as IntArray
            useEvent(kind, value, (text as ByteArray).decodeToString(), questions as Array<*>, secret as BooleanArray)
        }
        view?.onPictureChanged()
    }

    /** Use one event. The numbers are those of sv_event_kind. */
    private fun useEvent(kind: Int, value: Int, text: String, questions: Array<*>, secret: BooleanArray) {
        when (kind) {
            1 -> connected = true
            2 -> question = Question.Trust(text, value != 0)
            3 -> question = Question.Credentials(value != 0)
            4 -> question = Question.More(text, questions.map { (it as ByteArray).decodeToString() }, secret.toList())
            5 -> name = text
            7 -> view?.onCursorChanged()
            8 -> clipboard(text)
            9 -> recorded = value != 0
            11 -> {
                question = null
                connected = false
                ended = text
            }
        }
    }
}
