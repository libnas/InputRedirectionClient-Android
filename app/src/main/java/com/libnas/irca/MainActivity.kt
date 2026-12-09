package com.libnas.irca

import android.app.Activity
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.text.Html
import android.text.method.LinkMovementMethod
import android.util.TypedValue
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.WindowManager
import android.widget.TextView
import androidx.annotation.Keep
import androidx.appcompat.app.AlertDialog
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.ViewCompositionStrategy
import androidx.core.view.WindowCompat
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.lifecycleScope
import com.google.androidgamesdk.GameActivity
import com.libnas.irca.model.ClientViewModel
import com.libnas.irca.model.NativeGateway
import com.libnas.irca.model.LocalInterfaceDiscovery
import com.libnas.irca.model.ThemeMode
import com.libnas.irca.ui.InputRedirectionApp
import com.libnas.irca.ui.AppFonts
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** GameActivity keeps the existing native input and UDP loop; Compose owns the UI. */
class MainActivity : GameActivity(), NativeGateway {
    private lateinit var clientViewModel: ClientViewModel
    private var nativeReady = false
    private var localNetworkJob: Job? = null
    private var localInterfaces = emptyArray<String>()

    private external fun setLocalInterfaces(names: Array<String>)

    external fun initNative(path: String)
    external override fun saveIPAddress(input: String): String
    external override fun getCfgIP(): String
    external override fun setInvertAB(flg: Boolean)
    external override fun getInvertAB(): Boolean
    external override fun setInvertXY(flg: Boolean)
    external override fun getInvertXY(): Boolean
    external override fun setKeyMapMode(mode: Int)
    external override fun getKeyMapMode(): Int
    external override fun setSwapJoysticks(flg: Boolean)
    external override fun getSwapJoysticks(): Boolean
    external override fun getKeyMapping(inputIdx: Int): Int
    external override fun enterKeyCapture(n3dsKeyIndex: Int)
    external override fun exitKeyCapture()
    external override fun resolveKeyConflict(accept: Boolean, sessionId: Int)
    external override fun getCaptureSessionId(): Int
    external override fun resetKeyMapping()
    external override fun getInputKeyName(inputIdx: Int): String
    external override fun setRightStickMode(mode: Int)
    external override fun getRightStickMode(): Int
    external override fun setDisableCStick(disabled: Boolean)
    external override fun getDisableCStick(): Boolean
    external override fun setInvertY(inverted: Boolean)
    external override fun getInvertY(): Boolean
    external override fun setInvertCppY(inverted: Boolean)
    external override fun getInvertCppY(): Boolean
    external override fun setStickRangePercent(tenths: Int)
    external override fun getStickRangePercent(): Int
    external override fun setCppRangePercent(tenths: Int)
    external override fun getCppRangePercent(): Int
    external override fun saveInputSettings()
    external override fun selectKeyMapping(n3dsTarget: Int, physicalIndex: Int)
    external override fun getInputMonitor(): String

    @Suppress("DEPRECATION") // Transparent system bars are required on supported API 30–34.
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        WindowCompat.setDecorFitsSystemWindows(window, false)
        window.statusBarColor = Color.TRANSPARENT
        window.navigationBarColor = Color.TRANSPARENT
        window.isNavigationBarContrastEnforced = false
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        window.attributes = window.attributes.apply { preferredRefreshRate = 120f }

        clientViewModel = ViewModelProvider(this)[ClientViewModel::class.java]
        val preferences = getSharedPreferences("appearance", Activity.MODE_PRIVATE)
        val theme = ThemeMode.entries.firstOrNull {
            it.name == preferences.getString("theme", ThemeMode.SYSTEM.name)
        } ?: ThemeMode.SYSTEM
        clientViewModel.restoreTheme(theme)
        clientViewModel.onThemeChanged = {
            preferences.edit().putString("theme", it.name).apply()
        }
        clientViewModel.bind(this)
        setContentView(ComposeView(this).apply {
            id = R.id.compose_root
            setViewCompositionStrategy(ViewCompositionStrategy.DisposeOnViewTreeLifecycleDestroyed)
            setContent { InputRedirectionApp(clientViewModel, onAbout = ::showAbout) }
        })
        initNative(filesDir.absolutePath)
        watchLocalInterfaces()
        if (nativeReady) clientViewModel.onNativeReady()
    }

    /** Called after the native singleton/configuration is ready, including on recreation. */
    @Keep
    fun updateUI() = runOnUiThread {
        if (isDestroyed) return@runOnUiThread
        nativeReady = true
        setLocalInterfaces(localInterfaces)
        if (::clientViewModel.isInitialized && !isDestroyed) clientViewModel.onNativeReady()
    }

    private fun watchLocalInterfaces() {
        val discovery = LocalInterfaceDiscovery(applicationContext)
        localNetworkJob = lifecycleScope.launch(Dispatchers.IO) {
            while (isActive) {
                // Connectivity information is read off the UI and native input threads.
                val names = runCatching { discovery.allowedInterfaces() }.getOrDefault(emptyArray())
                withContext(Dispatchers.Main.immediate) {
                    if (!localInterfaces.contentEquals(names)) {
                        localInterfaces = names
                        if (nativeReady && !isDestroyed) setLocalInterfaces(names)
                    }
                }
                delay(1_000)
            }
        }
    }

    @Keep
    fun onCaptureResult(target: String, physical: String, conflict: Boolean, otherTarget: String?) =
        runOnUiThread {
            if (::clientViewModel.isInitialized && !isDestroyed) {
                clientViewModel.onCaptureResult(target, physical, conflict, otherTarget)
            }
        }

    // Route controller events before Compose focus consumes directions as UI navigation.
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (isController(event.source)) {
            return when (event.action) {
                KeyEvent.ACTION_DOWN -> super.onKeyDown(event.keyCode, event)
                KeyEvent.ACTION_UP -> super.onKeyUp(event.keyCode, event)
                else -> super.dispatchKeyEvent(event)
            }
        }
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean =
        if (isController(event.source)) super.onGenericMotionEvent(event)
        else super.dispatchGenericMotionEvent(event)

    override fun onPause() {
        clientViewModel.saveRanges()
        clientViewModel.cancelCapture()
        super.onPause()
    }

    override fun onDestroy() {
        localNetworkJob?.cancel()
        if (nativeReady) setLocalInterfaces(emptyArray())
        nativeReady = false
        clientViewModel.unbind(this)
        // GameActivity synchronously stops the native thread here.
        super.onDestroy()
    }

    private fun showAbout() {
        val message = getString(R.string.about_msg) + "<br><br>" +
            getString(R.string.about_version, BuildConfig.VERSION_NAME) + "<br><br>" +
            getString(R.string.about_disclaimer)
        val dark = when (clientViewModel.uiState.value.theme) {
            ThemeMode.DARK -> true
            ThemeMode.LIGHT -> false
            ThemeMode.SYSTEM -> resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK ==
                Configuration.UI_MODE_NIGHT_YES
        }
        val dialog = AlertDialog.Builder(this, if (dark) R.style.Theme_Irca_Dialog_Dark else R.style.Theme_Irca_Dialog_Light)
            .setTitle(R.string.about_title)
            .setMessage(Html.fromHtml(message, Html.FROM_HTML_MODE_LEGACY))
            .setPositiveButton(android.R.string.ok, null)
            .show()
        val fonts = AppFonts.resolve(this)
        if (fonts.usesBundledSans) {
            val labels = listOfNotNull(
                dialog.findViewById<TextView>(androidx.appcompat.R.id.alertTitle),
                dialog.getButton(AlertDialog.BUTTON_POSITIVE),
                dialog.getButton(AlertDialog.BUTTON_NEGATIVE),
                dialog.getButton(AlertDialog.BUTTON_NEUTRAL)
            )
            labels.forEach { label ->
                val original = label.typeface
                label.typeface = Typeface.create(fonts.sansTypeface,
                    original?.weight ?: 400, original?.isItalic ?: false)
            }
        }
        dialog.findViewById<TextView>(android.R.id.message)?.apply {
            // Preserve the platform face unless these interface characters need the offline font.
            typeface = fonts.sansTypeface
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
            setLineSpacing(0f, 1.35f)
            movementMethod = LinkMovementMethod.getInstance()
        }
    }

    private fun isController(source: Int): Boolean =
        source and InputDevice.SOURCE_GAMEPAD == InputDevice.SOURCE_GAMEPAD ||
        source and InputDevice.SOURCE_JOYSTICK == InputDevice.SOURCE_JOYSTICK ||
        source and InputDevice.SOURCE_DPAD == InputDevice.SOURCE_DPAD

    companion object {
        init { System.loadLibrary("irca") }
    }
}
