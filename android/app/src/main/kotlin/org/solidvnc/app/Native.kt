// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

/** Receives the calls of a connection. */
interface NativeCallbacks {
    /** There are new events or pixels. The call comes from a different thread. */
    fun onWake()

    /** A finger was down for a long time. The telephone can vibrate. */
    fun onHeld()
}

/**
 * An error of the C++ code, with a message for a person.
 * @param message  The UTF-8 text.
 */
class NativeError(message: ByteArray) : IllegalArgumentException(message.decodeToString())

/**
 * The functions of the C++ code. native/include/solidvnc_mobile.h describes
 * them. A Long is the address of a C++ object, and a ByteArray is UTF-8 text.
 *
 * Use the classes [AppData] and [RemoteSession], and not this object.
 */
object Native {
    init {
        System.loadLibrary("solidvnc_jni")
    }

    /** The settings of a computer. */
    const val VIEW_ONLY = 1
    const val CLIPBOARD = 2
    const val SOUND = 4
    const val REQUIRE_256_BIT = 8
    const val PREVIEW = 16
    const val VIDEO = 32
    const val DEFAULT_OPTIONS = CLIPBOARD or SOUND or PREVIEW or VIDEO

    /** The size of the small pictures. */
    const val PICTURE_WIDTH = 192
    const val PICTURE_HEIGHT = 108

    external fun version(): ByteArray
    external fun notices(): ByteArray
    external fun addressExamples(): ByteArray
    external fun checkAddress(address: ByteArray)
    external fun parseLink(link: ByteArray): ByteArray

    external fun appOpen(directory: ByteArray): Long
    external fun appFind(app: Long, words: ByteArray): Int
    external fun appComputerTexts(app: Long, index: Int): Array<ByteArray>
    external fun appComputerOptions(app: Long, index: Int): Int
    external fun appTarget(app: Long, words: ByteArray): ByteArray
    external fun appPut(app: Long, name: ByteArray, address: ByteArray, group: ByteArray, options: Int, oldName: ByteArray)
    external fun appRemove(app: Long, name: ByteArray)
    external fun appRecent(app: Long, index: Int): ByteArray?
    external fun appClearRecent(app: Long)
    external fun appPicture(app: Long, address: ByteArray, pixels: IntArray): Boolean

    external fun viewerOpen(app: Long, target: ByteArray, width: Int, height: Int, callbacks: NativeCallbacks): Long
    external fun viewerClose(viewer: Long)
    external fun viewerNextEvent(viewer: Long): Array<Any>?
    external fun viewerSecurityTexts(viewer: Long): Array<ByteArray>
    external fun viewerSecurityBits(viewer: Long): Int
    external fun viewerAnswerTrust(viewer: Long, accept: Boolean)
    external fun viewerSignIn(viewer: Long, user: ByteArray, password: ByteArray?)
    external fun viewerAnswerQuestions(viewer: Long, answers: Array<ByteArray>?)
    external fun viewerSetViewOnly(viewer: Long, on: Boolean)
    external fun viewerOption(viewer: Long, option: Int): Boolean
    external fun viewerSendClipboard(viewer: Long, text: ByteArray)
    external fun viewerLayout(viewer: Long, result: FloatArray)
    external fun viewerSetView(viewer: Long, width: Float, height: Float, covered: Float, unit: Float)
    external fun viewerSetTrackpad(viewer: Long, on: Boolean)
    external fun viewerTouch(viewer: Long, step: Int, finger: Int, x: Float, y: Float, time: Long): Int
    external fun viewerTick(viewer: Long, time: Long): Int
    external fun viewerMouse(viewer: Long, x: Float, y: Float, buttons: Int)
    external fun viewerScroll(viewer: Long, dx: Float, dy: Float)
    external fun viewerType(viewer: Long, text: ByteArray)
    external fun viewerCompose(viewer: Long, text: ByteArray)
    external fun viewerEndComposition(viewer: Long)
    external fun viewerPress(viewer: Long, keys: ByteArray)
    external fun viewerToggle(viewer: Long, modifier: Int)
    external fun viewerModifier(viewer: Long, modifier: Int): Int
    external fun viewerKey(viewer: Long, key: Int, name: ByteArray, down: Boolean): Boolean
    external fun viewerReleaseKeys(viewer: Long)

    external fun rendererCreate(): Long
    external fun rendererDelete(renderer: Long)
    external fun rendererSetViewer(renderer: Long, viewer: Long)
    external fun rendererUpdateCursor(renderer: Long)
    external fun rendererSurfaceCreated(renderer: Long)
    external fun rendererSurfaceDraw(renderer: Long, width: Int, height: Int, layout: FloatArray, cursorScale: Float)
}
