package com.libnas.irca.model

import androidx.lifecycle.SavedStateHandle
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.CoroutineDispatcher
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import org.json.JSONObject

/** UI state survives recreation; the Activity/native handle never outlives its binding. */
class ClientViewModel @JvmOverloads constructor(
    private val savedState: SavedStateHandle = SavedStateHandle(),
    private val workerDispatcher: CoroutineDispatcher = Dispatchers.IO
) : ViewModel() {
    private val _uiState = MutableStateFlow(ClientUiState(
        theme = enumValueOrDefault(savedState["theme"], ThemeMode.SYSTEM),
        screen = enumValueOrDefault(savedState["screen"], Screen.STATUS)
    ))
    val uiState = _uiState.asStateFlow()
    private val _monitor = MutableStateFlow(MonitorState())
    val monitor = _monitor.asStateFlow()
    var onThemeChanged: ((ThemeMode) -> Unit)? = null

    private val nativeLock = Any()
    private val writes = Mutex()
    private var gateway: NativeGateway? = null
    private var generation = 0
    private var nativeReady = false
    private var rangesDirty = false
    private var monitorJob: Job? = null

    fun bind(value: NativeGateway) {
        synchronized(nativeLock) {
            generation++
            gateway = value
            nativeReady = false
        }
        _uiState.update { it.copy(ready = false, pending = false, captureTarget = null, conflict = null) }
        _monitor.value = MonitorState()
    }

    fun unbind(value: NativeGateway) {
        synchronized(nativeLock) {
            if (gateway !== value) return
            if (nativeReady) {
                if (rangesDirty) value.saveInputSettings()
                value.exitKeyCapture()
            }
            rangesDirty = false
            gateway = null
            nativeReady = false
            generation++
        }
        onThemeChanged = null
        _uiState.update { it.copy(ready = false, pending = false, captureTarget = null, conflict = null) }
    }

    fun onNativeReady() {
        synchronized(nativeLock) {
            if (gateway == null) return
            nativeReady = true
        }
        submit { api ->
            // Enter the unified editor through the native migration path; already loaded
            // custom mappings must not be replaced by reloading an older disk profile.
            if (api.getKeyMapMode() != 1) api.setKeyMapMode(1)
        }
    }

    fun setToggle(setting: Setting, checked: Boolean) = submit { api ->
        when (setting) {
            Setting.INVERT_AB -> api.setInvertAB(checked)
            Setting.INVERT_XY -> api.setInvertXY(checked)
            Setting.SWAP_STICKS -> api.setSwapJoysticks(checked)
            Setting.DISABLE_C -> api.setDisableCStick(checked)
            Setting.INVERT_Y -> api.setInvertY(checked)
            Setting.INVERT_CPP_Y -> api.setInvertCppY(checked)
        }
    }

    fun setRightStickMode(mode: Int) {
        if (mode in 0..3) submit { it.setRightStickMode(mode) }
    }

    /** Range setters only change in-memory native state, so dragging never writes to disk. */
    fun setRange(cpp: Boolean, tenths: Int) {
        val clamped = tenths.coerceIn(500, 1000)
        synchronized(nativeLock) {
            val api = gateway ?: return
            if (!nativeReady) return
            if (cpp) api.setCppRangePercent(clamped) else api.setStickRangePercent(clamped)
            rangesDirty = true
        }
        _uiState.update {
            if (cpp) it.copy(cppRangePercent = clamped) else it.copy(stickRangePercent = clamped)
        }
    }

    fun saveRanges() = submit(refresh = false) { api ->
        if (rangesDirty) {
            api.saveInputSettings()
            rangesDirty = false
        }
    }

    fun saveIp(input: String) {
        val ip = input.trim()
        if (!InputRules.isValidIpv4(ip)) {
            _uiState.update { it.copy(ipError = true, saveError = false, ipSaved = false) }
            return
        }
        _uiState.update { it.copy(ipError = false, saveError = false, ipSaved = false) }
        submit { api ->
            val succeeded = api.saveIPAddress(ip) == "Saved Successfully."
            _uiState.update { it.copy(saveError = !succeeded, ipSaved = succeeded) }
        }
    }

    fun chooseMapping(target: Int, physical: Int) {
        if (!ordinaryTarget(target) || !InputRules.isSelectablePhysicalInput(physical)) return
        _uiState.update { it.copy(captureTarget = target, conflict = null) }
        submit { api ->
            api.exitKeyCapture()
            api.selectKeyMapping(target, physical)
        }
    }

    fun captureMapping(target: Int) {
        if (!ordinaryTarget(target)) return
        _uiState.update { it.copy(captureTarget = target, conflict = null) }
        submit { api ->
            api.exitKeyCapture()
            api.enterKeyCapture(target)
        }
    }

    fun cancelCapture() {
        _uiState.update { it.copy(captureTarget = null, conflict = null) }
        submit { it.exitKeyCapture() }
    }

    fun onCaptureResult(target: String, physical: String, conflict: Boolean, otherTarget: String?) {
        submit { api ->
            _uiState.update {
                if (conflict) it.copy(conflict = CaptureConflict(
                    target, physical, otherTarget.orEmpty(), api.getCaptureSessionId(),
                    otherTarget in setOf("POWER", "POWEROFF", "SHUTDOWN")
                )) else it.copy(captureTarget = null, conflict = null)
            }
        }
    }

    fun resolveConflict(accept: Boolean) {
        val conflict = _uiState.value.conflict ?: return
        _uiState.update { it.copy(conflict = null, captureTarget = null) }
        submit { it.resolveKeyConflict(accept && !conflict.special, conflict.sessionId) }
    }

    fun resetMappings() {
        _uiState.update { it.copy(captureTarget = null, conflict = null) }
        submit { api ->
            api.exitKeyCapture()
            api.resetKeyMapping()
            if (api.getKeyMapMode() != 1) api.setKeyMapMode(1)
        }
    }

    fun navigate(screen: Screen) {
        if (_uiState.value.screen == Screen.MAPPING && screen != Screen.MAPPING) cancelCapture()
        savedState["screen"] = screen.name
        _uiState.update { it.copy(screen = screen) }
    }

    fun restoreTheme(mode: ThemeMode) {
        if (!savedState.contains("theme")) _uiState.update { it.copy(theme = mode) }
    }

    fun setTheme(mode: ThemeMode) {
        savedState["theme"] = mode.name
        _uiState.update { it.copy(theme = mode) }
        onThemeChanged?.invoke(mode)
    }

    /** Caller polls only the visible status page while RESUMED. */
    fun refreshMonitor() {
        if (!_uiState.value.ready || monitorJob?.isActive == true) return
        val token = synchronized(nativeLock) { generation }
        monitorJob = viewModelScope.launch(workerDispatcher) {
            synchronized(nativeLock) {
                val api = gateway ?: return@synchronized
                if (token != generation || !nativeReady) return@synchronized
                val json = JSONObject(api.getInputMonitor())
                _monitor.value = MonitorState(
                    lastButton = json.optString("lastButton", "—"),
                    lastAxis = json.optString("lastAxis", "—"),
                    held = json.optString("held", "—"),
                    sent = json.optString("sent", "—"),
                    leftX = json.optDouble("leftX", 0.0).toFloat(),
                    leftY = json.optDouble("leftY", 0.0).toFloat(),
                    rightX = json.optDouble("rightX", 0.0).toFloat(),
                    rightY = json.optDouble("rightY", 0.0).toFloat()
                )
            }
        }
    }

    private fun submit(refresh: Boolean = true, action: (NativeGateway) -> Unit) {
        val token = synchronized(nativeLock) {
            if (!nativeReady || gateway == null) return
            generation
        }
        _uiState.update { it.copy(pending = true) }
        viewModelScope.launch(workerDispatcher) {
            writes.withLock {
                synchronized(nativeLock) {
                    val api = gateway ?: return@synchronized
                    if (token != generation || !nativeReady) return@synchronized
                    action(api)
                    if (refresh) readSnapshot(api)
                    _uiState.update { it.copy(pending = false) }
                }
            }
        }
    }

    private fun readSnapshot(api: NativeGateway) {
        val mappings = InputRules.targetMappings(List(InputRules.PHYSICAL_INPUT_COUNT) { api.getKeyMapping(it) })
        _uiState.update {
            it.copy(
                ready = true, ip = api.getCfgIP(),
                invertAB = mappings[0] == 1 && mappings[1] == 0,
                invertXY = mappings[2] == 3 && mappings[3] == 2,
                swapJoysticks = api.getSwapJoysticks(),
                keyMapMode = api.getKeyMapMode(),
                mappings = mappings,
                physicalNames = List(InputRules.PHYSICAL_INPUT_COUNT) { key -> api.getInputKeyName(key) },
                rightStickMode = api.getRightStickMode(), disableCStick = api.getDisableCStick(),
                invertY = api.getInvertY(), invertCppY = api.getInvertCppY(),
                stickRangePercent = api.getStickRangePercent(), cppRangePercent = api.getCppRangePercent()
            )
        }
    }

    private fun ordinaryTarget(target: Int) = target in InputRules.mappableTargetIndices
}

private inline fun <reified T : Enum<T>> enumValueOrDefault(value: String?, default: T): T =
    enumValues<T>().firstOrNull { it.name == value } ?: default
