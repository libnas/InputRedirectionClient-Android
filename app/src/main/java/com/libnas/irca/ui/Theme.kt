package com.libnas.irca.ui

import android.app.Activity
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.SideEffect
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalView
import androidx.core.view.WindowCompat
import com.libnas.irca.model.ThemeMode

private val LightColors = lightColorScheme(
    primary = Color(0xFF087F72), onPrimary = Color.White,
    primaryContainer = Color(0xFFD3F4EC), onPrimaryContainer = Color(0xFF075548),
    secondary = Color(0xFF546C79), secondaryContainer = Color(0xFFE3EDF1),
    background = Color(0xFFF3F6F8), onBackground = Color(0xFF172C38),
    surface = Color.White, onSurface = Color(0xFF172C38),
    surfaceVariant = Color(0xFFEBF1F4), onSurfaceVariant = Color(0xFF617480),
    outline = Color(0xFF82949D), outlineVariant = Color(0xFFDCE5EA),
    surfaceContainer = Color(0xFFEBF1F4), surfaceContainerLow = Color.White,
    surfaceContainerHigh = Color(0xFFE4EDF0)
)
private val DarkColors = darkColorScheme(
    primary = Color(0xFF74DDC9), onPrimary = Color(0xFF00392F),
    primaryContainer = Color(0xFF153E38), onPrimaryContainer = Color(0xFFA6F0DE),
    secondary = Color(0xFFA2B9C6), secondaryContainer = Color(0xFF253741),
    background = Color(0xFF0C141B), onBackground = Color(0xFFE2ECF2),
    surface = Color(0xFF14212A), onSurface = Color(0xFFE2ECF2),
    surfaceVariant = Color(0xFF20313C), onSurfaceVariant = Color(0xFF9CB0BE),
    outline = Color(0xFF6E8695), outlineVariant = Color(0xFF2B3D49),
    surfaceContainer = Color(0xFF14212A), surfaceContainerLow = Color(0xFF14212A),
    surfaceContainerHigh = Color(0xFF20313C)
)

@Composable
fun IrcaTheme(mode: ThemeMode = ThemeMode.SYSTEM, content: @Composable () -> Unit) {
    val dark = when (mode) {
        ThemeMode.SYSTEM -> isSystemInDarkTheme()
        ThemeMode.LIGHT -> false
        ThemeMode.DARK -> true
    }
    val view = LocalView.current
    if (!view.isInEditMode) {
        SideEffect {
            (view.context as? Activity)?.window?.let { window ->
                WindowCompat.getInsetsController(window, view).apply {
                    isAppearanceLightStatusBars = !dark
                    isAppearanceLightNavigationBars = !dark
                }
            }
        }
    }
    MaterialTheme(colorScheme = if (dark) DarkColors else LightColors, typography = Typography(), content = content)
}
