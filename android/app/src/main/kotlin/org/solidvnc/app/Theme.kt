// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
package org.solidvnc.app

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp

/** The colors of the SolidVNC brand. */
object Brand {
    val Navy = Color(0xFF17215C)
    val PaleBlue = Color(0xFFD3E4FF)
    val Coral = Color(0xFFFF7A59)
    val DeepCoral = Color(0xFFE4532F)
}

private val lightColors = lightColorScheme(
    primary = Brand.Navy, onPrimary = Color.White,
    primaryContainer = Brand.PaleBlue, onPrimaryContainer = Brand.Navy,
    secondary = Brand.Navy, secondaryContainer = Brand.PaleBlue, onSecondaryContainer = Brand.Navy,
    tertiary = Brand.DeepCoral,
    background = Color.White, onBackground = Brand.Navy,
    surface = Color.White, onSurface = Brand.Navy, onSurfaceVariant = Color(0xFF4A5380),
    surfaceContainerLow = Color(0xFFF4F7FD), surfaceContainer = Color(0xFFF4F7FD),
    surfaceContainerHigh = Color(0xFFF4F7FD), surfaceContainerHighest = Color(0xFFE6EDF9),
    outline = Color(0xFF7680A8), outlineVariant = Color(0xFFCBD5EA),
)

private val darkColors = darkColorScheme(
    primary = Brand.PaleBlue, onPrimary = Brand.Navy,
    primaryContainer = Brand.Navy, onPrimaryContainer = Brand.PaleBlue,
    secondary = Brand.PaleBlue, secondaryContainer = Color(0xFF2B3878), onSecondaryContainer = Brand.PaleBlue,
    tertiary = Brand.Coral,
    background = Color(0xFF0D1230), onBackground = Color(0xFFE6EDF9),
    surface = Color(0xFF0D1230), onSurface = Color(0xFFE6EDF9), onSurfaceVariant = Color(0xFFB2BDDD),
    surfaceContainerLow = Color(0xFF171E45), surfaceContainer = Color(0xFF171E45),
    surfaceContainerHigh = Color(0xFF1D2552), surfaceContainerHighest = Color(0xFF28315F),
    outline = Color(0xFF8A95BD), outlineVariant = Color(0xFF38426F),
)

/**
 * Use the colors of the brand for all parts in [content].
 * @param dark  True for light signs on a dark background.
 */
@Composable
fun SolidVncTheme(dark: Boolean = isSystemInDarkTheme(), content: @Composable () -> Unit) =
    MaterialTheme(if (dark) darkColors else lightColors, content = content)

/**
 * A button with a picture.
 * @param icon     The drawable of the picture.
 * @param label    The string for a person who cannot see the picture.
 * @param onClick  The action.
 */
@Composable
fun PictureButton(
    icon: Int,
    label: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    tint: Color = LocalContentColor.current,
    onClick: () -> Unit,
) = IconButton(onClick, modifier, enabled) {
    Icon(painterResource(icon), label, Modifier.size(24.dp), if (enabled) tint else tint.copy(alpha = 0.4f))
}

/** Refer to the other [PictureButton]. The label is the number of a string. */
@Composable
fun PictureButton(icon: Int, label: Int, modifier: Modifier = Modifier, enabled: Boolean = true, onClick: () -> Unit) =
    PictureButton(icon, stringResource(label), modifier, enabled, onClick = onClick)
