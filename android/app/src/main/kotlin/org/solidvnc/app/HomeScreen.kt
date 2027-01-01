// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyGridScope
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp

/** The dialogs of the list. */
private sealed interface HomeDialog {
    data class Edit(val computer: Computer) : HomeDialog
    data class Delete(val computer: Computer) : HomeDialog
    data object About : HomeDialog
}

/**
 * The list of computers.
 * @param model    The state of the app.
 * @param connect  Connects to the name of a computer or to an address.
 */
@Composable
fun HomeScreen(model: MainModel, connect: (String) -> Unit) {
    var dialog by remember { mutableStateOf<HomeDialog?>(null) }
    Surface(Modifier.fillMaxSize()) {
        Column {
            HomeHeader(
                model.words, model::search,
                onConnect = { if (model.words.isNotBlank()) connect(model.target(model.words)) },
                onAdd = { dialog = HomeDialog.Edit(Computer(address = addressIn(model))) },
                onAbout = { dialog = HomeDialog.About },
            )
            ComputerGrid(model, connect) { dialog = it }
        }
    }
    val close = { dialog = null }
    when (val current = dialog) {
        is HomeDialog.Edit -> ComputerDialog(current.computer, { model.save(it, current.computer.name) }, close)
        is HomeDialog.Delete -> AppDialog(
            "", stringResource(R.string.delete), { model.remove(current.computer); close() },
            stringResource(R.string.cancel), close,
        ) { Text(stringResource(R.string.delete_question, current.computer.name)) }
        HomeDialog.About -> AboutDialog(close)
        null -> Unit
    }
}

/** Get the address that the user typed, if it is not the start of a saved name. */
private fun addressIn(model: MainModel) = if (model.computers.isEmpty()) model.words.trim() else ""

/** The logo, the buttons and the search box. */
@Composable
private fun HomeHeader(
    words: String,
    onWords: (String) -> Unit,
    onConnect: () -> Unit,
    onAdd: () -> Unit,
    onAbout: () -> Unit,
) = Column(
    Modifier.fillMaxWidth().background(Brand.PaleBlue)
        .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Top + WindowInsetsSides.Horizontal))
        .padding(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 16.dp),
) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Image(painterResource(R.drawable.logo), stringResource(R.string.app_name))
        Spacer(Modifier.weight(1f))
        PictureButton(R.drawable.ic_add, stringResource(R.string.add_computer), tint = Brand.Navy, onClick = onAdd)
        PictureButton(R.drawable.ic_info, stringResource(R.string.about), tint = Brand.Navy, onClick = onAbout)
    }
    OutlinedTextField(
        words, onWords, Modifier.fillMaxWidth().padding(top = 8.dp),
        placeholder = { Text(stringResource(R.string.search_hint)) },
        leadingIcon = { Icon(painterResource(R.drawable.ic_search), null, Modifier.size(24.dp)) },
        trailingIcon = if (words.isEmpty()) null else ({
            PictureButton(R.drawable.ic_close, R.string.clear) { onWords("") }
        }),
        singleLine = true,
        shape = RoundedCornerShape(12.dp),
        keyboardOptions = KeyboardOptions(
            autoCorrectEnabled = false, keyboardType = KeyboardType.Uri, imeAction = ImeAction.Go,
        ),
        keyboardActions = KeyboardActions(onGo = { onConnect() }),
        colors = OutlinedTextFieldDefaults.colors(
            focusedContainerColor = MaterialTheme.colorScheme.surface,
            unfocusedContainerColor = MaterialTheme.colorScheme.surface,
            unfocusedBorderColor = Color.Transparent,
        ),
    )
}

/** The saved computers in their groups, and the last addresses. */
@Composable
private fun ComputerGrid(model: MainModel, connect: (String) -> Unit, onDialog: (HomeDialog) -> Unit) {
    val groups = model.computers.groupBy { it.group }.toSortedMap()
    val words = model.words.trim()
    LazyVerticalGrid(
        GridCells.Adaptive(160.dp),
        Modifier.fillMaxSize().imePadding()
            .windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Horizontal)),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        if (words.isNotEmpty()) {
            wide { LinkRow(R.drawable.ic_computer, stringResource(R.string.connect_to, model.target(words))) { connect(model.target(words)) } }
        } else if (groups.isEmpty()) {
            wide { EmptyText() }
        }
        for ((group, computers) in groups) {
            // One group without a name does not need a title.
            if (groups.size > 1 || group.isNotEmpty()) {
                wide { Title(group.ifEmpty { stringResource(R.string.other_computers) }) }
            }
            items(computers, { it.name }) { ComputerCard(it, model, connect, onDialog) }
        }
        if (words.isEmpty() && model.recent.isNotEmpty()) {
            wide {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Title(stringResource(R.string.recent), Modifier.weight(1f))
                    TextButton(model::clearRecent) { Text(stringResource(R.string.clear)) }
                }
            }
            items(model.recent, { "recent $it" }, { GridItemSpan(maxLineSpan) }) { address ->
                LinkRow(R.drawable.ic_recent, address) { connect(address) }
            }
        }
    }
}

/** Add an item that uses all columns. */
private fun LazyGridScope.wide(content: @Composable () -> Unit) =
    item(span = { GridItemSpan(maxLineSpan) }) { content() }

/** The title of a group. */
@Composable
private fun Title(text: String, modifier: Modifier = Modifier) = Text(
    text, modifier.padding(top = 8.dp).semantics { heading() },
    style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold,
)

/** One line that connects to an address. */
@Composable
private fun LinkRow(icon: Int, text: String, onClick: () -> Unit) = Row(
    Modifier.fillMaxWidth().clickable(onClick = onClick).padding(vertical = 12.dp),
    Arrangement.spacedBy(12.dp), Alignment.CenterVertically,
) {
    Icon(painterResource(icon), null, Modifier.size(24.dp), MaterialTheme.colorScheme.onSurfaceVariant)
    Text(text, maxLines = 1, overflow = TextOverflow.Ellipsis)
}

/** The help for an empty list. */
@Composable
private fun EmptyText() = Column(
    Modifier.fillMaxWidth().padding(24.dp), Arrangement.spacedBy(8.dp), Alignment.CenterHorizontally,
) {
    Text(stringResource(R.string.no_computers), style = MaterialTheme.typography.titleLarge)
    Text(stringResource(R.string.no_computers_help), color = MaterialTheme.colorScheme.onSurfaceVariant)
    Text(
        stringResource(R.string.address_examples, AppData.addressExamples),
        color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.bodySmall,
    )
}

/** One saved computer with its small picture. */
@Composable
private fun ComputerCard(
    computer: Computer,
    model: MainModel,
    connect: (String) -> Unit,
    onDialog: (HomeDialog) -> Unit,
) = Card({ connect(computer.name) }, colors = CardDefaults.cardColors(MaterialTheme.colorScheme.surfaceContainer)) {
    ComputerPicture(computer, model)
    Row(verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f).padding(start = 12.dp, top = 8.dp, bottom = 8.dp)) {
            Text(computer.name, fontWeight = FontWeight.Bold, maxLines = 1, overflow = TextOverflow.Ellipsis)
            if (computer.address != computer.name) {
                Text(
                    computer.address, style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis,
                )
            }
        }
        ComputerMenu(computer, onDialog)
    }
}

/** The last picture of the remote screen, or a sign if there is no picture. */
@Composable
private fun ComputerPicture(computer: Computer, model: MainModel) {
    val picture = remember(computer.address, model.pictures) { model.picture(computer.address)?.asImageBitmap() }
    Box(
        Modifier.fillMaxWidth().aspectRatio(16f / 9f).background(MaterialTheme.colorScheme.secondaryContainer),
        Alignment.Center,
    ) {
        if (picture != null) {
            Image(picture, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        } else {
            Icon(
                painterResource(R.drawable.ic_computer), null, Modifier.size(40.dp),
                MaterialTheme.colorScheme.onSecondaryContainer,
            )
        }
    }
}

/** The button with the menu of a computer. */
@Composable
private fun ComputerMenu(computer: Computer, onDialog: (HomeDialog) -> Unit) = Box {
    var open by remember { mutableStateOf(false) }
    PictureButton(R.drawable.ic_more, stringResource(R.string.options_for, computer.name)) { open = true }
    DropdownMenu(open, { open = false }) {
        for ((label, dialog) in listOf(
            R.string.edit to HomeDialog.Edit(computer),
            R.string.delete to HomeDialog.Delete(computer),
        )) {
            DropdownMenuItem({ Text(stringResource(label)) }, { open = false; onDialog(dialog) })
        }
    }
}
