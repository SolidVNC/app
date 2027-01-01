// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.unit.dp

/**
 * The base of all dialogs, with a button to continue and a button to stop.
 * @param title      The title, or an empty text.
 * @param confirm    The text of the button to continue.
 * @param onConfirm  The action of this button.
 * @param dismiss    The text of the other button, or null for one button only.
 * @param onDismiss  The action of the other button and of the back gesture.
 * @param enabled    False if the user cannot continue yet.
 * @param dangerous  Show a warning sign.
 * @param content    The contents, in a column that scrolls.
 */
@Composable
fun AppDialog(
    title: String,
    confirm: String,
    onConfirm: () -> Unit,
    dismiss: String?,
    onDismiss: () -> Unit,
    enabled: Boolean = true,
    dangerous: Boolean = false,
    content: @Composable () -> Unit,
) = AlertDialog(
    onDismissRequest = onDismiss,
    confirmButton = { TextButton(onConfirm, enabled = enabled) { Text(confirm) } },
    dismissButton = dismiss?.let { { TextButton(onDismiss) { Text(it) } } },
    icon = if (dangerous) ({ WarningSign() }) else null,
    title = if (title.isEmpty()) null else ({ Text(title) }),
    text = {
        Column(Modifier.verticalScroll(rememberScrollState()), Arrangement.spacedBy(12.dp)) { content() }
    },
)

/** The sign for a danger. */
@Composable
private fun WarningSign() = Icon(painterResource(R.drawable.ic_warning), null, tint = Color(0xFFE3A000))

/** Show a [message] with one button. */
@Composable
fun MessageDialog(message: String, onClose: () -> Unit) =
    AppDialog("", stringResource(R.string.close), onClose, null, onClose) { Text(message) }

/**
 * A box for one line of text.
 * @param secret  Hide the text.
 * @param type    The type of the on-screen keyboard.
 */
@Composable
fun TextBox(
    value: String,
    label: String,
    modifier: Modifier = Modifier,
    secret: Boolean = false,
    help: String? = null,
    type: KeyboardType = KeyboardType.Text,
    onChange: (String) -> Unit,
) = OutlinedTextField(
    value, onChange, modifier.fillMaxWidth(),
    label = { Text(label) },
    supportingText = help?.let { { Text(it) } },
    singleLine = true,
    visualTransformation = if (secret) PasswordVisualTransformation() else VisualTransformation.None,
    keyboardOptions = KeyboardOptions(autoCorrectEnabled = false, keyboardType = if (secret) KeyboardType.Password else type),
)

/** The dialogs that are possible on each screen. */
@Composable
fun MainDialogs(model: MainModel, connect: (String) -> Unit) {
    model.error?.let { MessageDialog(it) { model.error = null } }
    model.link?.let { address ->
        AppDialog(
            stringResource(R.string.link_title),
            stringResource(R.string.connect), { model.closeLink(); connect(address) },
            stringResource(R.string.cancel), model::closeLink,
        ) { Text(stringResource(R.string.link_text, address)) }
    }
}

/** The names of the settings of a computer. */
private val options = listOf(
    Native.VIEW_ONLY to R.string.option_view_only,
    Native.CLIPBOARD to R.string.option_clipboard,
    Native.SOUND to R.string.option_sound,
    Native.PREVIEW to R.string.option_preview,
    Native.REQUIRE_256_BIT to R.string.option_256,
)

/**
 * The dialog to add or change a computer.
 * @param computer  The first values. An empty name is for a new computer.
 * @param onSave    Saves the computer, and returns an error or null.
 * @param onClose   Closes the dialog.
 */
@Composable
fun ComputerDialog(computer: Computer, onSave: (Computer) -> String?, onClose: () -> Unit) {
    var new by remember { mutableStateOf(computer) }
    var error by remember { mutableStateOf<String?>(null) }
    AppDialog(
        stringResource(if (computer.name.isEmpty()) R.string.add_computer else R.string.edit_computer),
        stringResource(R.string.save),
        {
            error = onSave(new)
            if (error == null) onClose()
        },
        stringResource(R.string.cancel), onClose, enabled = new.address.isNotBlank(),
    ) {
        error?.let { Text(it, color = MaterialTheme.colorScheme.error) }
        TextBox(
            new.address, stringResource(R.string.address), type = KeyboardType.Uri,
            help = stringResource(R.string.address_examples, AppData.addressExamples),
        ) { new = new.copy(address = it) }
        TextBox(new.name, stringResource(R.string.name), help = stringResource(R.string.name_help)) {
            new = new.copy(name = it)
        }
        TextBox(new.group, stringResource(R.string.group), help = stringResource(R.string.name_help)) {
            new = new.copy(group = it)
        }
        Column {
            for ((option, label) in options) {
                CheckRow(stringResource(label), new.options and option != 0) {
                    new = new.copy(options = new.options xor option)
                }
            }
        }
    }
}

/** A setting that is on or off. */
@Composable
private fun CheckRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit) = Row(
    Modifier.fillMaxWidth().toggleable(checked, role = Role.Checkbox, onValueChange = onChange),
    verticalAlignment = Alignment.CenterVertically,
) {
    Checkbox(checked, null, Modifier.padding(12.dp))
    Text(label)
}

/** The version and the license notices. */
@Composable
fun AboutDialog(onClose: () -> Unit) {
    var notices by remember { mutableStateOf(false) }
    AppDialog(stringResource(R.string.about), stringResource(R.string.close), onClose, null, onClose) {
        Text(stringResource(R.string.version, AppData.version))
        if (notices) {
            Text(AppData.notices, style = MaterialTheme.typography.bodySmall)
        } else {
            TextButton({ notices = true }) { Text(stringResource(R.string.notices)) }
        }
    }
}

/**
 * Show the question of a connection.
 * @param question  The question.
 * @param session   The connection.
 */
@Composable
fun QuestionDialog(question: Question, session: RemoteSession) = when (question) {
    is Question.Trust -> TrustDialog(question, session)
    is Question.Credentials -> SignInDialog(question, session)
    is Question.More -> MoreDialog(question, session)
}

/** Ask if this is the correct computer. */
@Composable
private fun TrustDialog(question: Question.Trust, session: RemoteSession) = AppDialog(
    stringResource(if (question.dangerous) R.string.trust_changed else R.string.trust_new),
    stringResource(R.string.continue_anyway), { session.answerTrust(true) },
    stringResource(R.string.cancel), { session.answerTrust(false) },
    dangerous = question.dangerous,
) {
    Text(question.explanation)
    SecurityTexts(session.security)
}

/** Show the data that two persons can compare. */
@Composable
fun SecurityTexts(security: Security) {
    if (security.catchphrase.isNotEmpty()) {
        LabeledText(R.string.catchphrase, security.catchphrase, FontWeight.Bold)
    }
    if (security.fingerprint.isNotEmpty()) {
        LabeledText(R.string.fingerprint, security.fingerprint, family = FontFamily.Monospace)
    }
}

/** A small label above a text. */
@Composable
private fun LabeledText(label: Int, text: String, weight: FontWeight? = null, family: FontFamily? = null) = Column {
    Text(stringResource(label), style = MaterialTheme.typography.labelMedium)
    Text(text, color = MaterialTheme.colorScheme.onSurface, fontWeight = weight, fontFamily = family)
}

/** Show if other people can read the data. */
@Composable
fun EncryptionText(security: Security) {
    if (security.bits > 0) {
        Text(stringResource(R.string.encrypted, security.bits))
    } else {
        Text(stringResource(R.string.not_encrypted), color = MaterialTheme.colorScheme.error)
    }
}

/** Ask for the user name and the password. */
@Composable
private fun SignInDialog(question: Question.Credentials, session: RemoteSession) {
    var user by remember { mutableStateOf("") }
    var password by remember { mutableStateOf("") }
    AppDialog(
        stringResource(R.string.sign_in_to, session.target),
        stringResource(R.string.sign_in), { session.signIn(user, password) },
        stringResource(R.string.cancel), { session.signIn("", null) },
    ) {
        EncryptionText(session.security)
        if (question.userName) TextBox(user, stringResource(R.string.user_name)) { user = it }
        TextBox(password, stringResource(R.string.password), secret = true) { password = it }
    }
}

/** Ask the questions of the server. The title shows who asks, because the server selects the text. */
@Composable
private fun MoreDialog(question: Question.More, session: RemoteSession) {
    val answers = remember(question) { mutableStateListOf(*Array(question.items.size) { "" }) }
    AppDialog(
        stringResource(R.string.questions_title, session.target),
        stringResource(R.string.continue_anyway), { session.answerQuestions(answers.toList()) },
        stringResource(R.string.cancel), { session.answerQuestions(null) },
    ) {
        if (question.text.isNotEmpty()) Text(question.text)
        question.items.forEachIndexed { index, item ->
            TextBox(answers[index], item, secret = question.secret[index]) { answers[index] = it }
        }
    }
}
