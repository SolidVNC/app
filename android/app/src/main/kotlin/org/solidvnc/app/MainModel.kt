// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.app.Application
import android.content.ClipData
import android.content.ClipboardManager
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel

/**
 * The state of the app. It continues when Android makes a new activity.
 * @param application  The [SolidVncApplication].
 */
class MainModel(application: Application) : AndroidViewModel(application) {
    private val data = (application as SolidVncApplication).data
    private val clipboard = application.getSystemService(ClipboardManager::class.java)

    /** The text in the search box. */
    var words by mutableStateOf("")
        private set
    var computers by mutableStateOf(data.find(""))
        private set
    var recent by mutableStateOf(data.recent())
        private set

    /** The list shows new small pictures after a change of this number. */
    var pictures by mutableIntStateOf(0)
        private set
    var session by mutableStateOf<RemoteSession?>(null)
        private set

    /** The address in a link that the user did not permit yet. */
    var link by mutableStateOf<String?>(null)
        private set

    /** An error to show. */
    var error by mutableStateOf<String?>(null)

    /** Tells if one finger moves the pointer. This mode stays for the next connection. */
    var trackpad by mutableStateOf(false)
        private set

    /** Find the computers for new [words]. */
    fun search(words: String) {
        this.words = words
        computers = data.find(words)
    }

    /**
     * Save a computer.
     * @param oldName  Refer to [AppData.put].
     * @return The error for the user, or null.
     */
    fun save(computer: Computer, oldName: String): String? = errorOf {
        data.put(computer, oldName)
        refresh()
    }

    /** Delete a computer. */
    fun remove(computer: Computer) {
        error = errorOf { data.remove(computer.name) }
        refresh()
    }

    /** Delete the last addresses. */
    fun clearRecent() {
        error = errorOf { data.clearRecent() }
        refresh()
    }

    /** Get the small picture of a computer. */
    fun picture(address: String) = data.picture(address)

    /** Get the address for the text in the search box. */
    fun target(words: String) = data.target(words)

    /** Show the question about a link from a different app. */
    fun openLink(text: String) {
        error = errorOf { link = AppData.parseLink(text) }
    }

    /** Forget the link. */
    fun closeLink() {
        link = null
    }

    /**
     * Connect to a computer.
     * @param target  The name of a saved computer, or an address.
     * @param width   The width of the screen in dp.
     * @param height  The height of the screen in dp.
     */
    fun connect(target: String, width: Int, height: Int) {
        session?.close()
        session = null
        error = errorOf {
            session = RemoteSession(data, target, width, height, ::setClipboard).also { it.setTrackpad(trackpad) }
        }
    }

    /** End the connection, and show the list. */
    fun disconnect() {
        session?.close()
        session = null
        search("")
        refresh()
    }

    /** Change between the touch mode and the trackpad mode. */
    fun changeMode() {
        trackpad = !trackpad
        session?.setTrackpad(trackpad)
    }

    /** Get the text in the clipboard of the telephone. */
    fun clipboardText(): String? =
        clipboard.primaryClip?.takeIf { it.itemCount > 0 }?.getItemAt(0)?.coerceToText(getApplication())?.toString()

    override fun onCleared() {
        session?.close()
    }

    /** Put a text from the remote computer in the clipboard of the telephone. */
    private fun setClipboard(text: String) =
        clipboard.setPrimaryClip(ClipData.newPlainText(session?.name.orEmpty(), text))

    /** Read the lists again. */
    private fun refresh() {
        computers = data.find(words)
        recent = data.recent()
        pictures++
    }

    /** Do an action, and get its error for the user. */
    private inline fun errorOf(action: () -> Unit): String? = try {
        action()
        null
    } catch (error: NativeError) {
        error.message
    }
}
