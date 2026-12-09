package com.libnas.irca.ui

import android.app.Activity
import androidx.compose.ui.semantics.ProgressBarRangeInfo
import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.test.assertContentDescriptionEquals
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.assertIsNotEnabled
import androidx.compose.ui.test.assertIsOff
import androidx.compose.ui.test.assertIsOn
import androidx.compose.ui.test.assertRangeInfoEquals
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performSemanticsAction
import androidx.lifecycle.ViewModelProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.libnas.irca.MainActivity
import com.libnas.irca.R
import com.libnas.irca.model.ClientUiState
import com.libnas.irca.model.ClientViewModel
import com.libnas.irca.model.InputRules
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.ExternalResource
import org.junit.rules.RuleChain
import org.junit.rules.TestRule
import org.junit.runner.RunWith
import java.io.File
import java.util.Locale

/** Real Compose controls -> ViewModel -> JNI -> persisted native configuration. */
@RunWith(AndroidJUnit4::class)
class ClientSettingsTest {
    private val compose = createAndroidComposeRule<MainActivity>()
    private val context get() = InstrumentationRegistry.getInstrumentation().targetContext
    private lateinit var originalConfig: Map<File, ByteArray?>
    private var originalTheme: String? = null

    // Outer rule runs before the Activity is launched and restores only after it is closed.
    private val configuration = object : ExternalResource() {
        override fun before() {
            originalConfig = listOf("config.json").associate { name ->
                val file = File(context.filesDir, name)
                file to if (file.exists()) file.readBytes() else null
            }
            originalConfig.keys.forEach { it.delete() }
            val preferences = context.getSharedPreferences("appearance", Activity.MODE_PRIVATE)
            originalTheme = preferences.getString("theme", null)
            preferences.edit().remove("theme").commit()
        }

        override fun after() {
            originalConfig.forEach { (file, bytes) ->
                if (bytes == null) file.delete() else file.writeBytes(bytes)
            }
            val editor = context.getSharedPreferences("appearance", Activity.MODE_PRIVATE).edit()
            if (originalTheme == null) editor.remove("theme") else editor.putString("theme", originalTheme)
            editor.commit()
        }
    }

    @get:Rule val rules: TestRule = RuleChain.outerRule(configuration).around(compose)

    @Test fun mappingPickerHasNoHomeChoiceAndRetainsOtherPhysicalKeys() {
        awaitState { it.ready }
        compose.onNodeWithTag("nav_mapping").performClick()
        compose.onNodeWithTag("map_0").performScrollTo().performClick()
        compose.onNodeWithText("HOME").assertDoesNotExist()
        compose.onNodeWithText(context.getString(R.string.mapping_none)).assertExists()
        compose.onNodeWithText(context.getString(R.string.mapping_share_key)).assertExists()
        compose.onNodeWithText(context.getString(R.string.mapping_capture_key)).assertExists()
    }

    @Test fun unifiedMappingQuickSwapPreservesCustomProfileAndPersists() {
        awaitState { it.ready && it.keyMapMode == 1 }
        compose.onNodeWithTag("nav_mapping").performClick()
        compose.onNodeWithTag("mapping_mode_0").assertDoesNotExist()
        compose.onNodeWithTag("mapping_mode_1").assertDoesNotExist()
        compose.onNodeWithTag("mapping_mode_2").assertDoesNotExist()
        compose.onNodeWithTag("swap_sticks").assertDoesNotExist()
        compose.onNodeWithTag("map_0").performScrollTo().assertIsDisplayed()
        compose.activityRule.scenario.onActivity { assertEquals(1, it.getKeyMapMode()) }
        compose.onNodeWithTag("map_2").performScrollTo().performClick()
        compose.onNodeWithText(context.getString(R.string.mapping_none)).performClick()
        awaitState { it.mappings[2] == -1 && it.captureTarget == null && !it.pending }
        compose.onNodeWithTag("quick_swap_ab").performScrollTo().performClick()
        awaitState { it.invertAB && it.mappings[0] == 1 && it.mappings[1] == 0 && it.mappings[2] == -1 && !it.pending }
        compose.activityRule.scenario.onActivity { activity ->
            assertTrue(activity.getInvertAB())
            assertEquals(1, activity.getKeyMapping(0))
            assertEquals(0, activity.getKeyMapping(1))
            assertTrue((0 until InputRules.PHYSICAL_INPUT_COUNT).none { activity.getKeyMapping(it) == 2 })
        }

        compose.activityRule.scenario.recreate()
        awaitState { it.ready && it.keyMapMode == 1 && it.mappings[2] == -1 && it.invertAB }
        compose.activityRule.scenario.onActivity { activity ->
            assertEquals(1, activity.getKeyMapping(0))
            assertEquals(0, activity.getKeyMapping(1))
            assertTrue((0 until InputRules.PHYSICAL_INPUT_COUNT).none { activity.getKeyMapping(it) == 2 })
        }
    }

    @Test fun conversionForcesCStickOffAndRangePersistsThroughRecreation() {
        awaitState { it.ready }
        compose.onNodeWithTag("nav_sticks").performClick()
        compose.onNodeWithTag("swap_sticks").assertIsDisplayed().performClick()
        awaitState { it.swapJoysticks && !it.pending }
        compose.activityRule.scenario.onActivity { assertTrue(it.getSwapJoysticks()) }
        compose.activityRule.scenario.onActivity { assertFalse(it.getDisableCStick()) }
        compose.onNodeWithTag("stick_mode_1").performScrollTo().performClick()
        awaitState { it.rightStickMode == 1 && it.disableCStick && !it.pending }
        compose.activityRule.scenario.onActivity { assertTrue(it.getDisableCStick()) }
        compose.onNodeWithText(context.getString(R.string.disable_c))
            .performScrollTo().assertIsNotEnabled()

        compose.onNodeWithTag("stick_mode_0").performScrollTo().performClick()
        awaitState { it.rightStickMode == 0 && !it.disableCStick && !it.pending }
        compose.activityRule.scenario.onActivity { assertFalse(it.getDisableCStick()) }
        compose.onNodeWithTag("circle_range").performScrollTo()
            .performSemanticsAction(SemanticsActions.SetProgress) { setProgress -> setProgress(753f) }
        awaitState { it.stickRangePercent == 753 && !it.pending }
        compose.activityRule.scenario.onActivity { assertEquals(753, it.getStickRangePercent()) }

        compose.activityRule.scenario.recreate()
        awaitState { it.ready && it.stickRangePercent == 753 }
        compose.activityRule.scenario.onActivity { activity ->
            assertEquals(753, activity.getStickRangePercent())
            assertFalse(activity.getDisableCStick())
            assertTrue(activity.getSwapJoysticks())
        }
    }

    @Test fun abQuickSwapTracksManualBindingsAndPersistsExactPair() {
        verifyQuickSwapPair(0, 1, "quick_swap_ab") { it.invertAB }
    }

    @Test fun xyQuickSwapTracksManualBindingsAndPersistsExactPair() {
        verifyQuickSwapPair(2, 3, "quick_swap_xy") { it.invertXY }
    }

    @Test fun physicalStickRangesFollowSwapLabelsEditsAndRecreation() {
        awaitState { it.ready && !it.swapJoysticks && !it.pending }
        compose.activityRule.scenario.onActivity { activity ->
            val vm = ViewModelProvider(activity)[ClientViewModel::class.java]
            vm.setRange(false, 731)
            vm.setRange(true, 655)
            vm.saveRanges()
        }
        awaitState { it.stickRangePercent == 731 && it.cppRangePercent == 655 && !it.pending }
        compose.onNodeWithTag("nav_sticks").performClick()
        assertRangePresentationAndNative(swapped = false, circle = 731, cstick = 655)

        compose.onNodeWithTag("swap_sticks").performScrollTo().performClick()
        awaitState { it.swapJoysticks && it.stickRangePercent == 655 && it.cppRangePercent == 731 && !it.pending }
        assertRangePresentationAndNative(swapped = true, circle = 655, cstick = 731)
        compose.onNodeWithTag("circle_range").performScrollTo()
            .performSemanticsAction(SemanticsActions.SetProgress) { it(812f) }
        awaitState { it.stickRangePercent == 812 && it.cppRangePercent == 731 && !it.pending }
        assertRangePresentationAndNative(swapped = true, circle = 812, cstick = 731)
        compose.onNodeWithTag("cstick_range").performScrollTo()
            .performSemanticsAction(SemanticsActions.SetProgress) { it(684f) }
        awaitState { it.stickRangePercent == 812 && it.cppRangePercent == 684 && !it.pending }
        assertRangePresentationAndNative(swapped = true, circle = 812, cstick = 684)

        compose.onNodeWithTag("swap_sticks").performScrollTo().performClick()
        awaitState { !it.swapJoysticks && it.stickRangePercent == 684 && it.cppRangePercent == 812 && !it.pending }
        assertRangePresentationAndNative(swapped = false, circle = 684, cstick = 812)
        compose.onNodeWithTag("swap_sticks").performScrollTo().performClick()
        awaitState { it.swapJoysticks && it.stickRangePercent == 812 && it.cppRangePercent == 684 && !it.pending }
        compose.activityRule.scenario.onActivity {
            ViewModelProvider(it)[ClientViewModel::class.java].saveRanges()
        }
        awaitState { !it.pending }
        compose.activityRule.scenario.recreate()
        awaitState { it.ready && it.swapJoysticks && it.stickRangePercent == 812 && it.cppRangePercent == 684 && !it.pending }
        compose.onNodeWithTag("nav_sticks").performClick()
        assertRangePresentationAndNative(swapped = true, circle = 812, cstick = 684)
        compose.onNodeWithTag("swap_sticks").performScrollTo().performClick()
        awaitState { !it.swapJoysticks && it.stickRangePercent == 684 && it.cppRangePercent == 812 && !it.pending }
        assertRangePresentationAndNative(swapped = false, circle = 684, cstick = 812)
    }

    private fun assertRangePresentationAndNative(swapped: Boolean, circle: Int, cstick: Int) {
        val circleLabel = context.getString(
            if (swapped) R.string.ui_range_right_stick else R.string.ui_range_left_stick,
            context.getString(R.string.ui_circle_pad)
        )
        val cstickLabel = context.getString(
            if (swapped) R.string.ui_range_left_stick else R.string.ui_range_right_stick,
            context.getString(R.string.ui_c_stick)
        )
        listOf(Triple("circle_range", circleLabel, circle), Triple("cstick_range", cstickLabel, cstick))
            .forEach { (tag, label, value) ->
                compose.onNodeWithTag(tag).performScrollTo()
                    .assertContentDescriptionEquals(label)
                    .assertRangeInfoEquals(ProgressBarRangeInfo(value.toFloat(), 500f..1000f, 499))
                compose.onNodeWithText(String.format(Locale.ROOT, "%.1f%%", value / 10f))
                    .performScrollTo().assertIsDisplayed()
            }
        compose.activityRule.scenario.onActivity {
            assertEquals(swapped, it.getSwapJoysticks())
            assertEquals(circle, it.getStickRangePercent())
            assertEquals(cstick, it.getCppRangePercent())
        }
    }

    private fun verifyQuickSwapPair(
        first: Int,
        second: Int,
        tag: String,
        checked: (ClientUiState) -> Boolean
    ) {
        awaitState { it.ready && it.keyMapMode == 1 && !it.pending }
        compose.onNodeWithTag("nav_mapping").performClick()
        compose.onNodeWithTag(tag).performScrollTo().assertIsOff().performClick()
        awaitState { checked(it) && it.mappings[first] == second && it.mappings[second] == first && !it.pending }
        compose.onNodeWithTag(tag).assertIsOn()
        assertNativePair(first, second, crossed = true)

        // Breaking just one side manually must immediately clear the switch.
        chooseNativeMapping(first, -1)
        awaitState { it.mappings[first] == -1 && !checked(it) && !it.pending }
        compose.onNodeWithTag(tag).assertIsOff()

        // Completing the reciprocal pair manually must turn it back on.
        chooseNativeMapping(first, second)
        awaitState { checked(it) && it.mappings[first] == second && it.mappings[second] == first && !it.pending }
        compose.onNodeWithTag(tag).assertIsOn().performClick()
        awaitState { !checked(it) && it.mappings[first] == first && it.mappings[second] == second && !it.pending }
        compose.onNodeWithTag(tag).assertIsOff()
        assertNativePair(first, second, crossed = false)

        // Start from defaults and create the exact pair through the real conflict/capture callback.
        chooseNativeMapping(first, second)
        awaitState { checked(it) && it.mappings[first] == second && it.mappings[second] == first && !it.pending }
        compose.onNodeWithTag(tag).assertIsOn()
        compose.activityRule.scenario.recreate()
        awaitState { it.ready && checked(it) && it.mappings[first] == second && it.mappings[second] == first && !it.pending }
        compose.onNodeWithTag("nav_mapping").performClick()
        compose.onNodeWithTag(tag).performScrollTo().assertIsOn()
        assertNativePair(first, second, crossed = true)
    }

    private fun chooseNativeMapping(target: Int, physical: Int) {
        awaitState { !it.pending && it.conflict == null }
        lateinit var activity: MainActivity
        compose.activityRule.scenario.onActivity { activity = it }
        // JNI is intentionally invoked from the instrumentation thread, as live capture is,
        // so its UI callback is posted without blocking the native mapping mutex on the UI thread.
        activity.selectKeyMapping(target, physical)
        awaitState { it.conflict != null || (it.mappings[target] == physical && !it.pending) }
        if (currentState().conflict != null) {
            compose.onNodeWithText(context.getString(R.string.conflict_continue)).performClick()
        }
        awaitState { it.conflict == null && it.mappings[target] == physical && !it.pending }
    }

    private fun assertNativePair(first: Int, second: Int, crossed: Boolean) {
        compose.activityRule.scenario.onActivity { activity ->
            assertEquals(if (crossed) second else first, activity.getKeyMapping(first))
            assertEquals(if (crossed) first else second, activity.getKeyMapping(second))
            assertEquals(crossed, if (first == 0) activity.getInvertAB() else activity.getInvertXY())
        }
    }

    private fun currentState(): ClientUiState {
        lateinit var state: ClientUiState
        compose.activityRule.scenario.onActivity {
            state = ViewModelProvider(it)[ClientViewModel::class.java].uiState.value
        }
        return state
    }

    private fun awaitState(predicate: (ClientUiState) -> Boolean) {
        compose.waitUntil(timeoutMillis = 5_000) {
            var matches = false
            compose.activityRule.scenario.onActivity { activity ->
                matches = predicate(ViewModelProvider(activity)[ClientViewModel::class.java].uiState.value)
            }
            matches
        }
    }
}
