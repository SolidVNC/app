// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.annotation.SuppressLint
import android.content.Context
import android.opengl.GLSurfaceView
import android.text.InputType
import android.view.HapticFeedbackConstants
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.PointerIcon
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

/**
 * Shows the remote picture, and gives the touches and the keys to the connection.
 * @param context  The context of the activity.
 */
class RemoteView(context: Context) : GLSurfaceView(context), SessionView {
    private val density = resources.displayMetrics.density
    private val renderer = Native.rendererCreate()

    /** The layout for the thread that draws. The interface thread makes a new array for each change. */
    @Volatile
    private var layout = FloatArray(LAYOUT_SIZE)

    private var covered = 0

    /** The connection to show. */
    var session: RemoteSession? = null
        set(value) {
            if (field === value) return
            field?.view = null
            field = value
            Native.rendererSetViewer(renderer, value?.handle ?: 0)
            value?.view = this
            Native.rendererUpdateCursor(renderer)
            updateSize()
        }

    init {
        isFocusable = true
        isFocusableInTouchMode = true
        // The app draws the mouse pointer of the remote computer.
        pointerIcon = PointerIcon.getSystemIcon(context, PointerIcon.TYPE_NULL)
        setEGLContextClientVersion(3)
        setRenderer(object : Renderer {
            private var width = 0
            private var height = 0

            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) = Native.rendererSurfaceCreated(renderer)

            override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                this.width = width
                this.height = height
            }

            override fun onDrawFrame(gl: GL10?) =
                Native.rendererSurfaceDraw(renderer, width, height, layout, density * CURSOR_SCALE)
        })
        renderMode = RENDERMODE_WHEN_DIRTY
    }

    /** Release the C++ object. Do not use the view after this call. */
    fun release() {
        session = null
        onPause()  // This waits for the thread that draws.
        Native.rendererDelete(renderer)
    }

    /**
     * Tell how much of the view the keyboard covers.
     * @param height  The height at the bottom in pixels.
     */
    fun setCovered(height: Int) {
        if (covered == height) return
        covered = height
        updateSize()
    }

    /** Open or close the on-screen keyboard. */
    fun showKeyboard(on: Boolean) {
        val keyboard = context.getSystemService(InputMethodManager::class.java)
        if (on) {
            requestFocus()
            keyboard.showSoftInput(this, 0)
        } else {
            keyboard.hideSoftInputFromWindow(windowToken, 0)
        }
    }

    override fun onPictureChanged() {
        layout = FloatArray(LAYOUT_SIZE).also { session?.layout(it) }
        requestRender()
    }

    override fun onCursorChanged() {
        Native.rendererUpdateCursor(renderer)
        requestRender()
    }

    override fun onHeld() {
        performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
    }

    override fun onClose() {
        session = null
    }

    override fun onSizeChanged(width: Int, height: Int, oldWidth: Int, oldHeight: Int) {
        super.onSizeChanged(width, height, oldWidth, oldHeight)
        updateSize()
    }

    /** Give the size to the connection. */
    private fun updateSize() {
        if (width > 0 && height > 0) session?.setView(width, height, covered, density)
    }

    // A tap has no function for the view itself, thus performClick() is not necessary.
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val session = session ?: return false
        if (event.getToolType(0) == MotionEvent.TOOL_TYPE_MOUSE) {
            session.mouse(event.x, event.y, remoteButtons(event.buttonState))
            return true
        }
        val index = event.actionIndex
        val step = when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> TouchStep.Down
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> TouchStep.Up
            MotionEvent.ACTION_CANCEL -> TouchStep.Cancel
            MotionEvent.ACTION_MOVE -> {
                for (i in 0 until event.pointerCount) {
                    session.touch(TouchStep.Move, event.getPointerId(i), event.getX(i), event.getY(i), event.eventTime)
                }
                return true
            }
            else -> return false
        }
        session.touch(step, event.getPointerId(index), event.getX(index), event.getY(index), event.eventTime)
        return true
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        val session = session ?: return false
        if (!event.isFromSource(InputDevice.SOURCE_CLASS_POINTER)) return super.onGenericMotionEvent(event)
        if (event.actionMasked == MotionEvent.ACTION_SCROLL) {
            val step = WHEEL_STEP * density
            session.scroll(
                -event.getAxisValue(MotionEvent.AXIS_HSCROLL) * step,
                event.getAxisValue(MotionEvent.AXIS_VSCROLL) * step,
            )
        } else {
            session.mouse(event.x, event.y, remoteButtons(event.buttonState))
        }
        return true
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean =
        sendKey(event, true) || super.onKeyDown(keyCode, event)

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean =
        sendKey(event, false) || super.onKeyUp(keyCode, event)

    /**
     * Send a key of a real keyboard. Some on-screen keyboards also use this way.
     * @return False if the key is for Android, for example the key for the volume.
     */
    private fun sendKey(event: KeyEvent, down: Boolean): Boolean {
        // The right button of a mouse also makes this key.
        if (event.keyCode == KeyEvent.KEYCODE_BACK) return event.isFromSource(InputDevice.SOURCE_MOUSE)
        if (event.isSystem) return false
        return session?.key(event.keyCode, keyName(event), down) ?: false
    }

    override fun onFocusChanged(gainFocus: Boolean, direction: Int, previouslyFocusedRect: android.graphics.Rect?) {
        super.onFocusChanged(gainFocus, direction, previouslyFocusedRect)
        if (!gainFocus) session?.releaseKeys()
    }

    override fun onWindowFocusChanged(hasWindowFocus: Boolean) {
        super.onWindowFocusChanged(hasWindowFocus)
        if (!hasWindowFocus) session?.releaseKeys()
    }

    override fun onCheckIsTextEditor() = true

    override fun onCreateInputConnection(attributes: EditorInfo): InputConnection {
        // The remote computer has its own corrections. This type also stops the suggestions.
        attributes.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD or
            InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        attributes.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_FLAG_NO_FULLSCREEN or
            EditorInfo.IME_ACTION_NONE
        return RemoteInput()
    }

    /** Gives the text of the on-screen keyboard to the connection. */
    private inner class RemoteInput : BaseInputConnection(this, false) {
        override fun commitText(text: CharSequence, newCursorPosition: Int): Boolean {
            session?.compose(text.toString())
            session?.endComposition()
            return true
        }

        override fun setComposingText(text: CharSequence, newCursorPosition: Int): Boolean {
            session?.compose(text.toString())
            return true
        }

        override fun finishComposingText(): Boolean {
            session?.endComposition()
            return true
        }

        override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
            repeat(beforeLength.coerceAtMost(MAX_DELETE)) { session?.press("backspace") }
            repeat(afterLength.coerceAtMost(MAX_DELETE)) { session?.press("delete") }
            return true
        }
    }

    private companion object {
        const val LAYOUT_SIZE = 5

        /** One pixel of the remote mouse pointer has this minimum size in dp. */
        const val CURSOR_SCALE = 0.8f

        /** The distance in dp for one step of a mouse wheel. It is a little more than the one of the C++ code. */
        const val WHEEL_STEP = 18.5f

        /** A keyboard never deletes more than one word. */
        const val MAX_DELETE = 64
    }
}

/** Change the mouse buttons of Android to those of sv_viewer_mouse(). */
private fun remoteButtons(buttons: Int): Int {
    fun bit(button: Int, value: Int) = if (buttons and button != 0) value else 0
    return bit(MotionEvent.BUTTON_PRIMARY, 1) or bit(MotionEvent.BUTTON_TERTIARY, 2) or
        bit(MotionEvent.BUTTON_SECONDARY, 4)
}

/** The names of the keys without a character, for sv_viewer_key(). */
private val keyNames = mapOf(
    KeyEvent.KEYCODE_ENTER to "enter", KeyEvent.KEYCODE_NUMPAD_ENTER to "enter",
    KeyEvent.KEYCODE_TAB to "tab", KeyEvent.KEYCODE_ESCAPE to "esc", KeyEvent.KEYCODE_SPACE to "space",
    KeyEvent.KEYCODE_DEL to "backspace", KeyEvent.KEYCODE_FORWARD_DEL to "delete",
    KeyEvent.KEYCODE_INSERT to "insert", KeyEvent.KEYCODE_MOVE_HOME to "home", KeyEvent.KEYCODE_MOVE_END to "end",
    KeyEvent.KEYCODE_PAGE_UP to "pageup", KeyEvent.KEYCODE_PAGE_DOWN to "pagedown",
    KeyEvent.KEYCODE_DPAD_LEFT to "left", KeyEvent.KEYCODE_DPAD_RIGHT to "right",
    KeyEvent.KEYCODE_DPAD_UP to "up", KeyEvent.KEYCODE_DPAD_DOWN to "down",
    KeyEvent.KEYCODE_SHIFT_LEFT to "shift", KeyEvent.KEYCODE_SHIFT_RIGHT to "shift",
    KeyEvent.KEYCODE_CTRL_LEFT to "ctrl", KeyEvent.KEYCODE_CTRL_RIGHT to "ctrl",
    KeyEvent.KEYCODE_ALT_LEFT to "alt",
    KeyEvent.KEYCODE_META_LEFT to "win", KeyEvent.KEYCODE_META_RIGHT to "win",
    KeyEvent.KEYCODE_SYSRQ to "print", KeyEvent.KEYCODE_BREAK to "pause",
)

/**
 * Get the name of a key for the C++ code.
 * @param event  The key.
 * @return The name or the character, or an empty text for an unknown key.
 */
private fun keyName(event: KeyEvent): String {
    keyNames[event.keyCode]?.let { return it }
    if (event.keyCode in KeyEvent.KEYCODE_F1..KeyEvent.KEYCODE_F12) {
        return "f${event.keyCode - KeyEvent.KEYCODE_F1 + 1}"
    }
    // The server applies Ctrl, Win and the left Alt key itself. The right Alt key selects a different character here.
    val leftAlt = if (event.metaState and KeyEvent.META_ALT_LEFT_ON != 0) KeyEvent.META_ALT_MASK else 0
    val metaState = event.metaState and (KeyEvent.META_CTRL_MASK or KeyEvent.META_META_MASK or leftAlt).inv()
    val character = event.getUnicodeChar(metaState)
    if (character == 0 || character and android.view.KeyCharacterMap.COMBINING_ACCENT != 0) return ""
    return String(Character.toChars(character))
}
