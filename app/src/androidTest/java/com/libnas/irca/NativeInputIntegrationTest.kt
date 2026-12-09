package com.libnas.irca

import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.compose.ui.platform.ComposeView
import androidx.lifecycle.ViewModelProvider
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import com.libnas.irca.model.ClientViewModel
import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Assert.assertEquals
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import kotlin.math.abs

/** Exercises the real GameActivity/JNI input path, rather than a fake NativeGateway. */
@RunWith(AndroidJUnit4::class)
class NativeInputIntegrationTest {
    private lateinit var originalConfig: Map<File, ByteArray?>

    @Before fun useDefaultConfiguration() {
        val directory = InstrumentationRegistry.getInstrumentation().targetContext.filesDir
        originalConfig = listOf("config.json").associate { name ->
            val file = File(directory, name)
            file to if (file.exists()) file.readBytes() else null
        }
        originalConfig.keys.forEach { it.delete() }
    }

    @After fun restoreConfiguration() {
        originalConfig.forEach { (file, bytes) ->
            if (bytes == null) file.delete() else file.writeBytes(bytes)
        }
    }

    @Test fun controllerButtonsAndAxesReachNativeWithComposeFocused() {
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            waitForReady(scenario)
            scenario.onActivity { activity ->
                assertEquals(120f, activity.window.attributes.preferredRefreshRate, 0f)
                activity.findViewById<ComposeView>(R.id.compose_root).requestFocus()
                dispatchKey(activity, KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_DOWN)
                dispatchKey(activity, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.ACTION_DOWN)
            }
            waitForMonitor(scenario) {
                it.getString("held").contains("A") && it.getString("held").contains("+→") &&
                    it.getString("sent").contains("A") && it.getString("sent").contains("+→")
            }
            scenario.onActivity { activity ->
                dispatchKey(activity, KeyEvent.KEYCODE_BUTTON_A, KeyEvent.ACTION_UP)
                dispatchKey(activity, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.ACTION_UP)
                dispatchStick(activity, 0.75f, -0.5f)
            }
            waitForMonitor(scenario) {
                it.getString("held") == "-" &&
                    abs(it.getDouble("leftX") - 0.75) < 0.001 &&
                    abs(it.getDouble("leftY") - 0.5) < 0.001
            }
            scenario.onActivity { dispatchStick(it, 0f, 0f) }
            waitForMonitor(scenario) {
                it.getDouble("leftX") == 0.0 && it.getDouble("leftY") == 0.0
            }
        }
    }

    @Test fun controllerInputStillWorksAfterActivityRecreation() {
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            waitForReady(scenario)
            scenario.recreate()
            waitForReady(scenario)
            scenario.onActivity {
                dispatchKey(it, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.ACTION_DOWN)
            }
            waitForMonitor(scenario) {
                it.getString("held").contains("B") && it.getString("sent").contains("B")
            }
            scenario.onActivity {
                dispatchKey(it, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.ACTION_UP)
            }
            waitForMonitor(scenario) { it.getString("held") == "-" }
        }
    }

    @Test fun stickSwapExchangesBothOutputsAndRestoresWithoutNewAxisEvents() {
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            waitForReady(scenario)
            scenario.onActivity { dispatchStick(it, 0.75f, -0.5f, -0.25f, 0.6f) }
            waitForMonitor(scenario) {
                abs(it.getDouble("leftX") - 0.75) < 0.001 &&
                    abs(it.getDouble("leftY") - 0.5) < 0.001 &&
                    abs(it.getDouble("rightX") + 0.25) < 0.001 &&
                    abs(it.getDouble("rightY") + 0.6) < 0.001
            }
            scenario.onActivity { it.setSwapJoysticks(true) }
            waitForMonitor(scenario) {
                abs(it.getDouble("leftX") + 0.25) < 0.001 &&
                    abs(it.getDouble("leftY") + 0.6) < 0.001 &&
                    abs(it.getDouble("rightX") - 0.75) < 0.001 &&
                    abs(it.getDouble("rightY") - 0.5) < 0.001
            }
            scenario.recreate()
            waitForReady(scenario)
            scenario.onActivity {
                assertTrue(it.getSwapJoysticks())
                dispatchStick(it, 0.75f, -0.5f, -0.25f, 0.6f)
            }
            waitForMonitor(scenario) {
                abs(it.getDouble("leftX") + 0.25) < 0.001 &&
                    abs(it.getDouble("rightX") - 0.75) < 0.001
            }
            scenario.onActivity { it.setSwapJoysticks(false) }
            waitForMonitor(scenario) {
                abs(it.getDouble("leftX") - 0.75) < 0.001 &&
                    abs(it.getDouble("leftY") - 0.5) < 0.001 &&
                    abs(it.getDouble("rightX") + 0.25) < 0.001 &&
                    abs(it.getDouble("rightY") + 0.6) < 0.001
            }
        }
    }

    private fun waitForReady(scenario: ActivityScenario<MainActivity>) = awaitCondition {
        var ready = false
        scenario.onActivity {
            ready = ViewModelProvider(it)[ClientViewModel::class.java].uiState.value.ready
        }
        ready
    }

    private fun waitForMonitor(
        scenario: ActivityScenario<MainActivity>,
        predicate: (JSONObject) -> Boolean
    ) = awaitCondition {
        var matches = false
        scenario.onActivity { matches = predicate(JSONObject(it.getInputMonitor())) }
        matches
    }

    private fun awaitCondition(predicate: () -> Boolean) {
        val deadline = SystemClock.elapsedRealtime() + 5_000
        while (SystemClock.elapsedRealtime() < deadline) {
            if (predicate()) return
            SystemClock.sleep(20)
        }
        assertTrue("Native input/state did not become ready within 5 seconds", predicate())
    }

    private fun dispatchKey(activity: MainActivity, code: Int, action: Int) {
        val now = SystemClock.uptimeMillis()
        activity.dispatchKeyEvent(KeyEvent(
            now, now, action, code, 0, 0, 7, 0, 0, InputDevice.SOURCE_GAMEPAD
        ))
    }

    private fun dispatchStick(activity: MainActivity, x: Float, y: Float, rx: Float = 0f, ry: Float = 0f) {
        val now = SystemClock.uptimeMillis()
        val properties = MotionEvent.PointerProperties().apply { id = 0 }
        val coordinates = MotionEvent.PointerCoords().apply {
            setAxisValue(MotionEvent.AXIS_X, x)
            setAxisValue(MotionEvent.AXIS_Y, y)
            setAxisValue(MotionEvent.AXIS_Z, rx)
            setAxisValue(MotionEvent.AXIS_RZ, ry)
        }
        val event = MotionEvent.obtain(
            now, now, MotionEvent.ACTION_MOVE, 1, arrayOf(properties), arrayOf(coordinates),
            0, 0, 1f, 1f, 7, 0, InputDevice.SOURCE_JOYSTICK, 0
        )
        try {
            activity.dispatchGenericMotionEvent(event)
        } finally {
            event.recycle()
        }
    }
}
