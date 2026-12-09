package com.libnas.irca.ui

import androidx.compose.ui.test.assertIsDisplayed
import android.app.Activity
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.performClick
import androidx.lifecycle.ViewModelProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.libnas.irca.MainActivity
import com.libnas.irca.model.ClientViewModel
import com.libnas.irca.model.ThemeMode
import org.junit.Assert.assertEquals
import org.junit.Rule
import org.junit.Test
import org.junit.rules.ExternalResource
import org.junit.rules.RuleChain
import org.junit.rules.TestRule
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class ClientNavigationTest {
    private val compose = createAndroidComposeRule<MainActivity>()
    private var originalTheme: String? = null
    private val appearance = object : ExternalResource() {
        override fun before() {
            originalTheme = preferences().getString("theme", null)
        }

        override fun after() {
            val editor = preferences().edit()
            if (originalTheme == null) editor.remove("theme") else editor.putString("theme", originalTheme)
            editor.commit()
        }
    }
    @get:Rule val rules: TestRule = RuleChain.outerRule(appearance).around(compose)

    @Test fun bottomNavigationShowsSeparateScreens() {
        waitForNativeReady()
        compose.onNodeWithTag("nav_status").performClick()
        compose.onNodeWithTag("status_page").assertIsDisplayed()
        compose.onNodeWithTag("nav_mapping").performClick()
        compose.onNodeWithTag("mapping_page").assertIsDisplayed()
        compose.onNodeWithTag("nav_sticks").performClick()
        compose.onNodeWithTag("sticks_page").assertIsDisplayed()
        compose.onNodeWithTag("nav_status").performClick()
        compose.onNodeWithTag("status_page").assertIsDisplayed()
    }

    @Test fun themeMenuOffersSystemLightAndDark() {
        waitForNativeReady()
        listOf("dark" to ThemeMode.DARK, "light" to ThemeMode.LIGHT, "system" to ThemeMode.SYSTEM)
            .forEach { (tag, expected) ->
                compose.onNodeWithTag("theme_button").performClick()
                compose.onNodeWithTag("theme_$tag").performClick()
                compose.activityRule.scenario.onActivity {
                    assertEquals(expected, ViewModelProvider(it)[ClientViewModel::class.java].uiState.value.theme)
                }
            }
    }

    private fun waitForNativeReady() {
        compose.waitUntil(timeoutMillis = 5_000) {
            var ready = false
            compose.activityRule.scenario.onActivity {
                ready = ViewModelProvider(it)[ClientViewModel::class.java].uiState.value.ready
            }
            ready
        }
    }

    private fun preferences() = InstrumentationRegistry.getInstrumentation().targetContext
        .getSharedPreferences("appearance", Activity.MODE_PRIVATE)
}
