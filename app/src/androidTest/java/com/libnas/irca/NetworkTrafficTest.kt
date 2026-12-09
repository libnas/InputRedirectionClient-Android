package com.libnas.irca

import android.content.ComponentName
import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.net.TrafficStats
import android.os.Build
import android.os.SystemClock
import androidx.lifecycle.ViewModelProvider
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import com.libnas.irca.model.ClientViewModel

/** A local controller client must not request downloadable emoji fonts at startup. */
@RunWith(AndroidJUnit4::class)
class NetworkTrafficTest {
    @Test fun cellularOnlyEmulatorDoesNotTransmitControllerPackets() {
        // 10.0.2.2 is the emulator's local host alias. Never send this probe on a real modem.
        assumeTrue(Build.HARDWARE in setOf("ranchu", "goldfish"))
        val instrumentation = InstrumentationRegistry.getInstrumentation()
        val context = instrumentation.targetContext
        val connectivity = context.getSystemService(ConnectivityManager::class.java)
        // Let this same regression probe run against v1.0, which lacked network-state permission.
        instrumentation.uiAutomation.adoptShellPermissionIdentity(android.Manifest.permission.ACCESS_NETWORK_STATE)
        val networks = try {
            connectivity.allNetworks.mapNotNull { connectivity.getNetworkCapabilities(it) }
        } finally {
            instrumentation.uiAutomation.dropShellPermissionIdentity()
        }
        assumeTrue(networks.any { it.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) })
        assumeTrue(networks.none {
            it.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) ||
                it.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)
        })
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            var activity: MainActivity? = null
            var ready = false
            val deadline = SystemClock.elapsedRealtime() + 15_000
            while (!ready && SystemClock.elapsedRealtime() < deadline) {
                scenario.onActivity {
                    activity = it
                    ready = ViewModelProvider(it)[ClientViewModel::class.java].uiState.value.ready
                }
                if (!ready) SystemClock.sleep(20)
            }
            org.junit.Assert.assertTrue("Native initialization", ready)
            val client = activity!!
            val originalIp = client.getCfgIP()
            try {
                client.saveIPAddress("10.0.2.2")
                SystemClock.sleep(1_500)
                val uid = context.applicationInfo.uid
                val before = TrafficStats.getUidTxBytes(uid)
                assumeTrue(before != TrafficStats.UNSUPPORTED.toLong())
                // Simulate a real controller event; the transmit policy must still block cellular.
                scenario.onActivity {
                    it.dispatchKeyEvent(android.view.KeyEvent(0, 0,
                        android.view.KeyEvent.ACTION_DOWN, android.view.KeyEvent.KEYCODE_BUTTON_A,
                        0, 0, 7, 0, 0, android.view.InputDevice.SOURCE_GAMEPAD))
                    it.dispatchKeyEvent(android.view.KeyEvent(0, 0,
                        android.view.KeyEvent.ACTION_UP, android.view.KeyEvent.KEYCODE_BUTTON_A,
                        0, 0, 7, 0, 0, android.view.InputDevice.SOURCE_GAMEPAD))
                }
                SystemClock.sleep(2_000)
                val after = TrafficStats.getUidTxBytes(uid)
                assertEquals("Controller input must not emit traffic on cellular", 0L, after - before)
            } finally {
                client.saveIPAddress(originalIp)
            }
        }
    }

    @Test fun startupDisablesDownloadableEmojiFontsAndRetainsLocalInitializers() {
        val context = InstrumentationRegistry.getInstrumentation().targetContext
        val provider = context.packageManager.getProviderInfo(
            ComponentName(context, "androidx.startup.InitializationProvider"),
            PackageManager.GET_META_DATA
        )
        val metadata = provider.metaData
        assertNotNull(metadata)
        assertFalse(metadata!!.containsKey("androidx.emoji2.text.EmojiCompatInitializer"))
        assertEquals("androidx.startup", metadata.getString("androidx.lifecycle.ProcessLifecycleInitializer"))
        assertEquals("androidx.startup", metadata.getString("androidx.profileinstaller.ProfileInstallerInitializer"))
    }

    @Test fun automaticEmojiFontInitializerIsNotPackaged() {
        val context = InstrumentationRegistry.getInstrumentation().targetContext
        try {
            Class.forName("androidx.emoji2.text.EmojiCompatInitializer", false, context.classLoader)
            org.junit.Assert.fail("Unused automatic emoji font initializer must be absent from the APK")
        } catch (_: ClassNotFoundException) {
            // The build removes the automatic initializer and retains the basic text helpers.
        }
    }

    @Test fun activityKeepsPlatformFontsWithoutConfiguringEmojiCompat() {
        ActivityScenario.launch(MainActivity::class.java).use { scenario ->
            scenario.onActivity {
                // Emoji is a runtime-only transitive dependency; no test dependency should enable it.
                val emoji = runCatching { Class.forName("androidx.emoji2.text.EmojiCompat") }.getOrNull()
                if (emoji != null) {
                    assertFalse("Startup must not configure a downloadable emoji font",
                        emoji.getMethod("isConfigured").invoke(null) as Boolean)
                }
            }
        }
    }
}
