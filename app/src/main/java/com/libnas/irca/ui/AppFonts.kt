package com.libnas.irca.ui

import android.content.Context
import android.content.res.Configuration
import android.graphics.Paint
import android.graphics.Typeface
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.ExperimentalTextApi
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontVariation
import androidx.compose.ui.text.font.FontWeight
import androidx.core.content.res.ResourcesCompat
import com.libnas.irca.R

/** Each visible code point is checked once; layout controls do not need glyphs. */
internal fun requiresBundledFont(requiredGlyphs: String, hasGlyph: (String) -> Boolean): Boolean {
    val checked = HashSet<Int>()
    var offset = 0
    while (offset < requiredGlyphs.length) {
        val codePoint = Character.codePointAt(requiredGlyphs, offset)
        offset += Character.charCount(codePoint)
        if (Character.isWhitespace(codePoint) || Character.isISOControl(codePoint) ||
            Character.getType(codePoint) == Character.FORMAT.toInt() || !checked.add(codePoint)) continue
        if (!hasGlyph(String(Character.toChars(codePoint)))) return true
    }
    return false
}

internal data class AppFontSelection(
    val sansTypeface: Typeface,
    val usesBundledSans: Boolean,
    val usesBundledMonospace: Boolean,
    val sansFamily: FontFamily?,
    val monospaceFamily: FontFamily
)

/** System fonts stay intact when they cover the interface; all fallback data is in the APK. */
internal object AppFonts {
    private data class Key(val requiredGlyphs: String, val configuration: Configuration)
    private data class Cached(val key: Key, val selection: AppFontSelection)

    // One entry only. A locale/font configuration change replaces it rather than growing a map.
    private var latest: Cached? = null

    fun resolve(context: Context): AppFontSelection = resolve(
        context,
        context.getString(R.string.app_font_required_glyphs),
        Configuration(context.resources.configuration)
    )

    @Synchronized
    private fun resolve(context: Context, probe: String, configuration: Configuration): AppFontSelection {
        val key = Key(probe, configuration)
        latest?.takeIf { it.key == key }?.let { return it.selection }
        val sans = Typeface.create("sans-serif", Typeface.NORMAL)
        val mono = Typeface.create("monospace", Typeface.NORMAL)
        fun missingGlyphs(typeface: Typeface): Boolean {
            val paint = Paint().apply { this.typeface = typeface; textSize = 16f }
            return requiresBundledFont(probe, paint::hasGlyph)
        }
        val needsSans = missingGlyphs(sans)
        val needsMono = missingGlyphs(mono)
        val bundled = if (needsSans || needsMono) {
            requireNotNull(ResourcesCompat.getFont(context, R.font.irca_fallback)) {
                "The bundled fallback font must be available offline"
            }
        } else null
        val bundledFamily = if (bundled != null) bundledComposeFamily() else null
        val selection = AppFontSelection(
            sansTypeface = if (needsSans) bundled!! else sans,
            usesBundledSans = needsSans,
            usesBundledMonospace = needsMono,
            sansFamily = if (needsSans) bundledFamily else null,
            monospaceFamily = if (needsMono) bundledFamily!! else FontFamily.Monospace
        )
        latest = Cached(key, selection)
        return selection
    }

    @Composable
    fun rememberSelection(): AppFontSelection {
        val context = LocalContext.current
        val configuration = LocalConfiguration.current
        val probe = stringResource(R.string.app_font_required_glyphs)
        return remember(context, configuration, probe) {
            resolve(context, probe, Configuration(configuration))
        }
    }

    @OptIn(ExperimentalTextApi::class)
    private fun bundledComposeFamily(): FontFamily = FontFamily(
        listOf(400, 500, 600, 700, 800).map { weight ->
            Font(
                resId = R.font.irca_fallback_variable,
                weight = FontWeight(weight),
                variationSettings = FontVariation.Settings(FontVariation.weight(weight))
            )
        }
    )
}

internal val LocalAppMonospaceFontFamily = staticCompositionLocalOf<FontFamily> { FontFamily.Monospace }
