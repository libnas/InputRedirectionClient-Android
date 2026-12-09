package com.libnas.irca.ui

import android.content.res.Configuration
import android.graphics.Paint
import android.graphics.Typeface
import android.os.LocaleList
import androidx.core.content.res.ResourcesCompat
import androidx.compose.ui.text.font.FontFamily
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.libnas.irca.R
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNotSame
import org.junit.Assert.assertSame
import org.junit.Test
import org.junit.runner.RunWith
import java.util.Locale

@RunWith(AndroidJUnit4::class)
class AppFontsTest {
    private val context get() = InstrumentationRegistry.getInstrumentation().targetContext

    @Test fun completeSystemFontsKeepTheirOriginalTypeface() {
        val probe = context.getString(R.string.app_font_required_glyphs)
        val selection = AppFonts.resolve(context)
        val sans = Typeface.create("sans-serif", Typeface.NORMAL)
        val mono = Typeface.create("monospace", Typeface.NORMAL)
        val paint = Paint().apply { textSize = 16f }
        paint.typeface = sans
        val needsSans = requiresBundledFont(probe, paint::hasGlyph)
        paint.typeface = mono
        val needsMono = requiresBundledFont(probe, paint::hasGlyph)
        assertEquals(needsSans, selection.usesBundledSans)
        assertEquals(needsMono, selection.usesBundledMonospace)
        if (!needsSans) assertEquals(sans, selection.sansTypeface)
        if (!needsMono) assertEquals(FontFamily.Monospace, selection.monospaceFamily)
    }

    @Test fun bundledFontLoadsOfflineAndCoversEverySupportedInterfaceCharacterAndWeight() {
        val bundled = ResourcesCompat.getFont(context, R.font.irca_fallback)
        assertNotNull(bundled)
        for (tag in listOf("en", "zh-CN", "zh-TW", "zh-HK")) {
            val config = Configuration(context.resources.configuration).apply {
                setLocales(LocaleList(Locale.forLanguageTag(tag)))
            }
            val localized = context.createConfigurationContext(config)
            val probe = localized.getString(R.string.app_font_required_glyphs)
            for (weight in listOf(400, 500, 600, 700, 800)) {
                val face = Typeface.create(bundled!!, weight, false)
                assertEquals(weight, face.weight)
                val paint = Paint().apply { typeface = face; textSize = 16f }
                assertFalse("Bundled font must cover $tag at weight $weight",
                    requiresBundledFont(probe, paint::hasGlyph))
            }
        }
    }

    @Test fun repeatedConfigurationIsReusedAndLocaleChangeReplacesTheSingleCacheEntry() {
        fun localized(tag: String) = context.createConfigurationContext(
            Configuration(context.resources.configuration).apply {
                setLocales(LocaleList(Locale.forLanguageTag(tag)))
            }
        )
        val english = localized("en")
        val chinese = localized("zh-CN")
        val first = AppFonts.resolve(english)
        assertSame(first, AppFonts.resolve(english))
        assertNotSame(first, AppFonts.resolve(chinese))
        // Returning to a previous locale builds a new current entry, not an ever-growing locale map.
        assertNotSame(first, AppFonts.resolve(english))
    }
}
