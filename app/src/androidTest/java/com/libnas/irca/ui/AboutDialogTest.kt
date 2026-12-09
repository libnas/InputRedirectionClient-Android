package com.libnas.irca.ui

import android.text.Spanned
import android.text.style.AbsoluteSizeSpan
import android.text.style.RelativeSizeSpan
import android.text.style.URLSpan
import android.widget.TextView
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.performClick
import androidx.test.espresso.Espresso.onView
import androidx.test.espresso.matcher.ViewMatchers.withId
import androidx.test.espresso.matcher.RootMatchers.isDialog
import androidx.test.ext.junit.runners.AndroidJUnit4
import com.libnas.irca.BuildConfig
import com.libnas.irca.MainActivity
import com.libnas.irca.R
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class AboutDialogTest {
    @get:Rule val compose = createAndroidComposeRule<MainActivity>()

    @Test fun launcherLabelUsesSimplifiedChineseForEveryChineseLocale() {
        val context = compose.activity
        val info = context.packageManager.getActivityInfo(context.componentName, 0)
        assertTrue(info.labelRes != 0)
        listOf("zh", "zh-CN", "zh-SG", "zh-TW", "zh-HK", "zh-MO", "zh-Hans", "zh-Hant", "en", "ja", "fr")
            .forEach { tag ->
                val config = android.content.res.Configuration(context.resources.configuration)
                config.setLocales(android.os.LocaleList(java.util.Locale.forLanguageTag(tag)))
                val resources = context.createConfigurationContext(config).resources
                assertEquals(tag, if (tag.startsWith("zh")) "3DS手柄映射" else "3DS controller remapping",
                    resources.getString(info.labelRes))
            }
    }

    @Test fun aboutUsesCurrentNameConsistentTypeAndSeparatedVersion() {
        val aboutLabel = compose.activity.getString(R.string.about_title)
        val version = compose.activity.getString(R.string.about_version, BuildConfig.VERSION_NAME)
        compose.onNodeWithContentDescription(aboutLabel).performClick()

        onView(withId(android.R.id.message)).inRoot(isDialog()).check { view, error ->
            if (error != null) throw error
            val message = view as TextView
            val text = message.text as Spanned
            assertTrue(text.startsWith("InputRedirectionClient-Android\n"))
            assertTrue("The version starts after a blank line", text.contains("\n\n$version\n\n"))
            assertEquals(0, text.getSpans(0, text.length, RelativeSizeSpan::class.java).size)
            assertEquals(0, text.getSpans(0, text.length, AbsoluteSizeSpan::class.java).size)
            val links = text.getSpans(0, text.length, URLSpan::class.java)
            assertEquals(5, links.size)
            assertEquals("InputRedirectionClient-Android", text.subSequence(
                text.getSpanStart(links.first()), text.getSpanEnd(links.first())).toString())
            assertEquals(15f, message.textSize / message.resources.displayMetrics.scaledDensity, 0.1f)
        }
    }
}
