// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.graphics.Bitmap

/**
 * A saved computer.
 * @property options  The settings, for example [Native.VIEW_ONLY].
 */
data class Computer(
    val name: String = "",
    val address: String = "",
    val group: String = "",
    val options: Int = Native.DEFAULT_OPTIONS,
)

/**
 * The saved computers and the other files of the app.
 * @param directory  The directory for the files.
 * @throws NativeError  A file is damaged.
 */
class AppData(directory: String) {
    /** The address of the C++ object. It exists until the app ends. */
    internal val handle = Native.appOpen(directory.encodeToByteArray())

    /**
     * Find saved computers.
     * @param words  The words to find. An empty text finds all of them.
     */
    fun find(words: String): List<Computer> = List(Native.appFind(handle, words.encodeToByteArray())) { index ->
        val (name, address, group) = Native.appComputerTexts(handle, index).map(ByteArray::decodeToString)
        Computer(name, address, group, Native.appComputerOptions(handle, index))
    }

    /** Get the last addresses that are not saved computers. */
    fun recent(): List<String> =
        generateSequence(0) { it + 1 }.map { Native.appRecent(handle, it) }.takeWhile { it != null }
            .map { it!!.decodeToString() }.toList()

    /** Delete the last addresses. */
    fun clearRecent() = Native.appClearRecent(handle)

    /**
     * Get the name of the computer that a person wants, or the text if it is an address.
     * @param words  The text in the search box.
     */
    fun target(words: String): String = Native.appTarget(handle, words.trim().encodeToByteArray()).decodeToString()

    /**
     * Add or change a computer.
     * @param computer  The computer.
     * @param oldName   The name of the computer to replace, or an empty text for a new one.
     * @throws NativeError  A value is not correct.
     */
    fun put(computer: Computer, oldName: String) = Native.appPut(
        handle, computer.name.encodeToByteArray(), computer.address.encodeToByteArray(),
        computer.group.encodeToByteArray(), computer.options, oldName.encodeToByteArray(),
    )

    /**
     * Delete a computer.
     * @param name  The name.
     */
    fun remove(name: String) = Native.appRemove(handle, name.encodeToByteArray())

    /**
     * Get the small picture of a computer.
     * @param address  The address.
     */
    fun picture(address: String): Bitmap? {
        val pixels = IntArray(Native.PICTURE_WIDTH * Native.PICTURE_HEIGHT)
        if (!Native.appPicture(handle, address.encodeToByteArray(), pixels)) return null
        return Bitmap.createBitmap(pixels, Native.PICTURE_WIDTH, Native.PICTURE_HEIGHT, Bitmap.Config.ARGB_8888)
    }

    companion object {
        /** The version of the app. */
        val version: String by lazy { Native.version().decodeToString() }

        /** The license notices of the parts that other projects made. */
        val notices: String by lazy { Native.notices().decodeToString() }

        /** Examples of addresses for a person. */
        val addressExamples: String by lazy { Native.addressExamples().decodeToString() }

        /**
         * Read a link, for example "vnc://office-pc".
         * @param link  The link.
         * @return The address.
         * @throws NativeError  The link is not correct.
         */
        fun parseLink(link: String): String = Native.parseLink(link.encodeToByteArray()).decodeToString()
    }
}
