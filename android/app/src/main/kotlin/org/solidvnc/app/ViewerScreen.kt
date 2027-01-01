// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import android.app.Activity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.LocalActivity
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.ime
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat

/** The dialogs of a connection that the user opens. */
private enum class ViewerDialog { Disconnect, Information, Gestures }

/** The actions of the toolbar. */
private class ToolbarActions(
    val onKeyboard: () -> Unit,
    val onDialog: (ViewerDialog) -> Unit,
    val onHide: () -> Unit,
)

/**
 * The screen of a connection.
 * @param model    The state of the app.
 * @param session  The connection.
 * @param connect  Connects to a computer again.
 */
@Composable
fun ViewerScreen(model: MainModel, session: RemoteSession, connect: (String) -> Unit) {
    var view by remember { mutableStateOf<RemoteView?>(null) }
    var keys by remember { mutableStateOf(false) }
    var toolbar by remember { mutableStateOf(true) }
    var dialog by remember { mutableStateOf<ViewerDialog?>(null) }

    FullScreen()
    BackHandler { dialog = ViewerDialog.Disconnect }
    CloseKeysWithKeyboard { keys = false }

    Box(Modifier.fillMaxSize().background(Color.Black)) {
        Picture(session, keys) { view = it }
        if (toolbar) {
            val actions = ToolbarActions(
                onKeyboard = { keys = !keys; view?.showKeyboard(keys) },
                onDialog = { dialog = it },
                onHide = { toolbar = false },
            )
            // The area around the remote picture is black.
            SolidVncTheme(dark = true) { Toolbar(model, session, actions, Modifier.align(Alignment.TopCenter)) }
        } else {
            SolidVncTheme(dark = true) { ShowToolbarButton { toolbar = true } }
        }
        if (session.recorded) RecordSign()
        if (!session.connected && session.ended == null) Progress(session)
    }

    val close = { dialog = null }
    when (dialog) {
        ViewerDialog.Disconnect -> AppDialog(
            "", stringResource(R.string.disconnect), model::disconnect, stringResource(R.string.cancel), close,
        ) { Text(stringResource(R.string.disconnect_question, session.target)) }
        ViewerDialog.Information -> InformationDialog(session, close)
        ViewerDialog.Gestures -> AppDialog(
            stringResource(R.string.gestures), stringResource(R.string.close), close, null, close,
        ) { Text(stringResource(if (model.trackpad) R.string.gestures_trackpad else R.string.gestures_touch)) }
        null -> Unit
    }
    session.question?.let { QuestionDialog(it, session) }
    EndOfSession(model, session, connect)
}

/** Show the reason of the end, or go to the list if the user ended the connection. */
@Composable
private fun EndOfSession(model: MainModel, session: RemoteSession, connect: (String) -> Unit) {
    val reason = session.ended ?: return
    if (reason.isEmpty()) {
        LaunchedEffect(session) { model.disconnect() }
        return
    }
    AppDialog(
        stringResource(R.string.ended),
        stringResource(R.string.connect_again), { connect(session.target) },
        stringResource(R.string.close), model::disconnect,
    ) { Text(reason) }
}

/** Hide the bars of Android and keep the screen on while the connection is visible. */
@Composable
private fun FullScreen() {
    val activity: Activity = LocalActivity.current ?: return
    val root = LocalView.current
    DisposableEffect(activity) {
        val bars = WindowCompat.getInsetsController(activity.window, root)
        bars.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        bars.hide(WindowInsetsCompat.Type.systemBars())
        root.keepScreenOn = true
        onDispose {
            bars.show(WindowInsetsCompat.Type.systemBars())
            root.keepScreenOn = false
        }
    }
}

/** Call [onClosed] when the user closes the on-screen keyboard. */
@Composable
private fun CloseKeysWithKeyboard(onClosed: () -> Unit) {
    val visible = WindowInsets.ime.getBottom(LocalDensity.current) > 0
    var opened by remember { mutableStateOf(false) }
    LaunchedEffect(visible) {
        if (opened && !visible) onClosed()
        opened = visible
    }
}

/**
 * The remote picture, and the row of keys above the on-screen keyboard.
 * @param keys    True to show the row of keys.
 * @param onView  Receives the view.
 */
@Composable
private fun Picture(session: RemoteSession, keys: Boolean, onView: (RemoteView) -> Unit) {
    val keyboard = WindowInsets.ime.getBottom(LocalDensity.current)
    var rowHeight by remember { mutableIntStateOf(0) }
    val description = session.name.ifEmpty { session.target }
    Box {
        AndroidView(
            factory = { context -> RemoteView(context).also(onView) },
            modifier = Modifier.fillMaxSize(),
            onRelease = RemoteView::release,
            update = { view ->
                view.session = session
                view.contentDescription = description
                view.setCovered(keyboard + if (keys) rowHeight else 0)
            },
        )
        if (keys) {
            val place = Modifier.align(Alignment.BottomCenter).imePadding().onSizeChanged { rowHeight = it.height }
            SolidVncTheme(dark = true) { KeyRow(session, place) }
        }
    }
}

/** The keys that an on-screen keyboard does not have, with their names for the C++ code. */
private val extraKeys = listOf(
    "Esc" to "esc", "Tab" to "tab", "←" to "left", "↓" to "down", "↑" to "up", "→" to "right",
    "Del" to "delete", "Home" to "home", "End" to "end", "PgUp" to "pageup", "PgDn" to "pagedown", "Ins" to "insert",
) + (1..12).map { "F$it" to "f$it" }

/** A row with the modifier keys and the [extraKeys]. */
@Composable
private fun KeyRow(session: RemoteSession, modifier: Modifier) = Surface(modifier.fillMaxWidth()) {
    Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 4.dp)) {
        for (key in KeyModifier.entries) {
            ModifierButton(key, session.modifiers[key.ordinal]) { session.toggle(key) }
        }
        for ((label, name) in extraKeys) TextButton({ session.press(name) }) { Text(label) }
    }
}

/**
 * The button of a modifier key.
 * @param state  0 for off, 1 for the next key only, and 2 for all keys.
 */
@Composable
private fun ModifierButton(key: KeyModifier, state: Int, onClick: () -> Unit) {
    val colors = MaterialTheme.colorScheme
    val background = listOf(Color.Transparent, colors.primaryContainer, colors.primary)[state]
    val text = listOf(colors.primary, colors.onPrimaryContainer, colors.onPrimary)[state]
    TextButton(onClick, Modifier.padding(horizontal = 2.dp).background(background, CircleShape)) {
        Text(key.label, color = text, fontWeight = if (state == 0) null else FontWeight.Bold)
    }
}

/** The buttons above the remote picture. */
@Composable
private fun Toolbar(model: MainModel, session: RemoteSession, actions: ToolbarActions, modifier: Modifier) = Surface(
    modifier.safeDrawingPadding().padding(8.dp), CircleShape, shadowElevation = 4.dp,
) {
    Row(Modifier.padding(horizontal = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        val input = session.connected && !session.viewOnly
        PictureButton(R.drawable.ic_keyboard, R.string.keyboard, enabled = input, onClick = actions.onKeyboard)
        if (model.trackpad) {
            PictureButton(R.drawable.ic_trackpad, R.string.mode_trackpad, enabled = input, onClick = model::changeMode)
        } else {
            PictureButton(R.drawable.ic_touch, R.string.mode_touch, enabled = input, onClick = model::changeMode)
        }
        ActionMenu(model, session, actions)
        PictureButton(R.drawable.ic_up, R.string.hide_toolbar, onClick = actions.onHide)
        PictureButton(R.drawable.ic_close, R.string.disconnect) { actions.onDialog(ViewerDialog.Disconnect) }
    }
}

/** The button with the other actions. */
@Composable
private fun ActionMenu(model: MainModel, session: RemoteSession, actions: ToolbarActions) = Box {
    var open by remember { mutableStateOf(false) }

    /** One line of the menu. */
    @Composable
    fun action(label: Int, enabled: Boolean = true, onClick: () -> Unit) =
        DropdownMenuItem({ Text(stringResource(label)) }, { open = false; onClick() }, enabled = enabled)

    PictureButton(R.drawable.ic_more, R.string.more_actions) { open = true }
    DropdownMenu(open, { open = false }) {
        val input = session.connected && !session.viewOnly
        action(R.string.send_ctrl_alt_del, input) { session.press("ctrl+alt+del") }
        action(R.string.send_clipboard, input && session.option(Native.CLIPBOARD)) {
            model.clipboardText()?.let(session::sendClipboard)
        }
        action(R.string.type_clipboard, input) { model.clipboardText()?.let(session::type) }
        DropdownMenuItem(
            { Text(stringResource(R.string.option_view_only)) },
            { open = false; session.changeViewOnly(!session.viewOnly) },
            leadingIcon = if (session.viewOnly) ({ Icon(painterResource(R.drawable.ic_check), null) }) else null,
        )
        action(R.string.gestures) { actions.onDialog(ViewerDialog.Gestures) }
        action(R.string.connection_information) { actions.onDialog(ViewerDialog.Information) }
    }
}

/** A small button for the hidden toolbar. */
@Composable
private fun BoxScope.ShowToolbarButton(onClick: () -> Unit) = Surface(
    Modifier.align(Alignment.TopCenter).safeDrawingPadding(), CircleShape,
    MaterialTheme.colorScheme.surface.copy(alpha = 0.6f),
) { PictureButton(R.drawable.ic_down, R.string.show_toolbar, onClick = onClick) }

/** The sign that the other computer records the session. */
@Composable
private fun BoxScope.RecordSign() = Surface(
    Modifier.align(Alignment.BottomStart).safeDrawingPadding().padding(8.dp), CircleShape, Brand.DeepCoral,
    Color.White,
) { Text(stringResource(R.string.recorded), Modifier.padding(horizontal = 12.dp, vertical = 6.dp)) }

/** The sign that the app waits for the remote computer. */
@Composable
private fun BoxScope.Progress(session: RemoteSession) = Column(
    Modifier.align(Alignment.Center), Arrangement.spacedBy(16.dp), Alignment.CenterHorizontally,
) {
    CircularProgressIndicator(Modifier.size(40.dp), Brand.PaleBlue)
    Text(stringResource(R.string.connecting, session.target), color = Color.White)
}

/** The protection of the connection. */
@Composable
private fun InformationDialog(session: RemoteSession, onClose: () -> Unit) = AppDialog(
    stringResource(R.string.connection_information), stringResource(R.string.close), onClose, null, onClose,
) {
    val security = session.security
    Text(session.name.ifEmpty { session.target }, fontWeight = FontWeight.Bold)
    EncryptionText(security)
    if (security.method.isNotEmpty()) Text(security.method)
    SecurityTexts(security)
}
