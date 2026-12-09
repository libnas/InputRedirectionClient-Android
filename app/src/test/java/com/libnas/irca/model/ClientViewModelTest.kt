package com.libnas.irca.model

import androidx.lifecycle.SavedStateHandle
import androidx.lifecycle.ViewModelStore
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.test.StandardTestDispatcher
import kotlinx.coroutines.test.advanceUntilIdle
import kotlinx.coroutines.test.resetMain
import kotlinx.coroutines.test.runTest
import kotlinx.coroutines.test.setMain
import org.junit.After
import org.junit.Assert.*
import org.junit.Before
import org.junit.Test

@OptIn(ExperimentalCoroutinesApi::class)
class ClientViewModelTest {
    private val dispatcher = StandardTestDispatcher()
    private val store = ViewModelStore()

    @Before fun setMain() { Dispatchers.setMain(dispatcher) }
    @After fun tearDown() { store.clear(); Dispatchers.resetMain() }

    private fun model(handle: SavedStateHandle = SavedStateHandle()): ClientViewModel =
        ClientViewModel(handle, dispatcher).also { store.put("client", it) }

    @Test fun doesNotReadOrWriteNativeBeforeReadinessCallback() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api)
        vm.setToggle(Setting.INVERT_AB, true)
        vm.refreshMonitor()
        advanceUntilIdle()
        assertFalse(vm.uiState.value.ready)
        assertTrue(api.calls.isEmpty())
        vm.onNativeReady()
        advanceUntilIdle()
        assertTrue(vm.uiState.value.ready)
        assertEquals("192.168.1.20", vm.uiState.value.ip)
    }

    @Test fun switchWritesOnceThenReadsAuthoritativeSnapshot() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        api.calls.clear()
        vm.setToggle(Setting.INVERT_AB, true)
        assertFalse(vm.uiState.value.invertAB)
        advanceUntilIdle()
        assertEquals(1, api.calls.count { it == "invertAB:true" })
        assertTrue(vm.uiState.value.invertAB)
        assertFalse(vm.uiState.value.pending)
    }

    @Test fun quickSwapStateAlwaysMatchesDisplayedMappingPairsInsteadOfCachedFlags() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        api.mappingMode = 1
        api.ab = true
        api.xy = true
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        assertFalse(vm.uiState.value.invertAB)
        assertFalse(vm.uiState.value.invertXY)
        api.ab = false
        api.xy = false
        api.mappings[0] = 1
        api.mappings[1] = 0
        api.mappings[2] = 3
        api.mappings[3] = 2
        vm.onNativeReady(); advanceUntilIdle()
        assertTrue(vm.uiState.value.invertAB)
        assertTrue(vm.uiState.value.invertXY)
        assertEquals(listOf(1, 0, 3, 2), vm.uiState.value.mappings.take(4))
    }

    @Test fun nativeReadinessEntersCustomModeAndRestoresSavedProfile() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val saved = api.mappings.toMutableList().apply { this[0] = 2; this[2] = 0 }
        api.savedCustomMappings = saved
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        assertEquals(1, api.mappingMode)
        assertEquals(1, vm.uiState.value.keyMapMode)
        assertEquals(2, vm.uiState.value.mappings[0])
        assertEquals(1, api.calls.count { it == "mappingMode:1" })
    }

    @Test fun nativeReadinessDoesNotReloadAlreadyActiveCustomProfile() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        api.mappingMode = 1
        api.mappings[0] = 2
        api.mappings[2] = 0
        // A stale disk profile must not replace an already loaded native profile.
        api.savedCustomMappings = api.defaultMappings.toList()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        assertEquals(2, vm.uiState.value.mappings[0])
        assertFalse(api.calls.contains("mappingMode:1"))
    }

    @Test fun resettingMappingsKeepsUnifiedCustomModeAndFreshDefaults() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        api.mappingMode = 1
        api.resetReturnsSimple = true
        api.mappings[0] = 2
        api.mappings[2] = 0
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.resetMappings(); advanceUntilIdle()
        assertEquals(1, api.mappingMode)
        assertEquals(1, vm.uiState.value.keyMapMode)
        assertEquals(0, vm.uiState.value.mappings[0])
        assertEquals(2, vm.uiState.value.mappings[2])
    }

    @Test fun queuedWritesCannotTouchUnboundNativeHandle() = runTest(dispatcher) {
        val oldApi = FakeNativeGateway()
        val newApi = FakeNativeGateway()
        val vm = model()
        vm.bind(oldApi); vm.onNativeReady(); advanceUntilIdle()
        vm.setToggle(Setting.INVERT_AB, true)
        vm.unbind(oldApi)
        val oldCallCount = oldApi.calls.size
        vm.bind(newApi); vm.onNativeReady()
        advanceUntilIdle()
        assertEquals(oldCallCount, oldApi.calls.size)
        assertFalse(oldApi.ab)
        assertFalse(newApi.ab)
        // A late teardown belonging to the old Activity cannot detach the new one.
        vm.unbind(oldApi)
        vm.setToggle(Setting.INVERT_AB, true)
        advanceUntilIdle()
        assertTrue(newApi.ab)
    }

    @Test fun unbindFlushesDirtyRangesEvenWhenPauseSaveIsStillQueued() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.setRange(false, 731)
        vm.setRange(true, 655)
        assertEquals(731, api.leftRange)
        assertEquals(655, api.rightRange)
        assertEquals(0, api.saves)
        vm.saveRanges()
        vm.unbind(api)
        assertEquals(1, api.saves)
        advanceUntilIdle()
        assertEquals(1, api.saves)
    }

    @Test fun swappedRangeSnapshotsKeepEditsWithTheirPhysicalStick() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.setRange(false, 731)
        vm.setRange(true, 655)
        vm.setToggle(Setting.SWAP_STICKS, true); advanceUntilIdle()
        assertEquals(655, vm.uiState.value.stickRangePercent)
        assertEquals(731, vm.uiState.value.cppRangePercent)
        vm.setRange(false, 812)
        vm.setRange(true, 684)
        vm.setToggle(Setting.SWAP_STICKS, false); advanceUntilIdle()
        assertEquals(684, vm.uiState.value.stickRangePercent)
        assertEquals(812, vm.uiState.value.cppRangePercent)
        vm.setToggle(Setting.SWAP_STICKS, false); advanceUntilIdle()
        assertEquals(684, vm.uiState.value.stickRangePercent)
        assertEquals(812, vm.uiState.value.cppRangePercent)
    }

    @Test fun protectedConflictCannotBeAcceptedAndUsesNativeSession() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.captureMapping(0); advanceUntilIdle()
        vm.onCaptureResult("A", "SHARE", true, "POWER")
        advanceUntilIdle()
        assertTrue(vm.uiState.value.conflict!!.special)
        assertEquals(42, vm.uiState.value.conflict!!.sessionId)
        vm.resolveConflict(true); advanceUntilIdle()
        assertEquals(false to 42, api.resolved)
        assertNull(vm.uiState.value.captureTarget)
        assertNull(vm.uiState.value.conflict)
    }

    @Test fun leavingMappingCancelsCapture() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.navigate(Screen.MAPPING)
        vm.captureMapping(2); advanceUntilIdle()
        assertEquals(2, api.capturedTarget)
        vm.navigate(Screen.STICKS); advanceUntilIdle()
        assertNull(api.capturedTarget)
        assertNull(vm.uiState.value.captureTarget)
        assertEquals(Screen.STICKS, vm.uiState.value.screen)
    }

    @Test fun outOfRangeSelectionDoesNotWriteNativeOrDisturbAnActiveCapture() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        vm.captureMapping(2); advanceUntilIdle()
        api.calls.clear()

        vm.chooseMapping(0, 18)
        advanceUntilIdle()

        assertTrue(api.calls.isEmpty())
        assertEquals(2, vm.uiState.value.captureTarget)
        assertEquals(2, api.capturedTarget)
    }

    @Test fun compactLastPhysicalInputsAreBothForwardedForNativeConflictHandling() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()
        api.calls.clear()

        vm.chooseMapping(0, 16)
        advanceUntilIdle()
        vm.chooseMapping(1, 17)
        advanceUntilIdle()

        assertEquals(listOf("selectMapping:0:16", "selectMapping:1:17"),
            api.calls.filter { it.startsWith("selectMapping:") })
    }

    @Test fun compactDpadTargetCanBeCapturedButProtectedTargetCannot() = runTest(dispatcher) {
        val api = FakeNativeGateway()
        val vm = model()
        vm.bind(api); vm.onNativeReady(); advanceUntilIdle()

        vm.captureMapping(11)
        advanceUntilIdle()
        assertEquals(11, api.capturedTarget)
        api.calls.clear()
        vm.captureMapping(15)
        advanceUntilIdle()

        assertTrue(api.calls.isEmpty())
        assertEquals(11, vm.uiState.value.captureTarget)
        assertEquals(11, api.capturedTarget)
    }

    @Test fun savedNavigationAndThemeTakePrecedenceOverInitialPreferences() = runTest(dispatcher) {
        val handle = SavedStateHandle()
        val vm = model(handle)
        vm.restoreTheme(ThemeMode.DARK)
        assertEquals(ThemeMode.DARK, vm.uiState.value.theme)
        vm.setTheme(ThemeMode.LIGHT)
        vm.navigate(Screen.STICKS)
        val restored = model(SavedStateHandle(mapOf(
            "theme" to handle.get<String>("theme"), "screen" to handle.get<String>("screen")
        )))
        restored.restoreTheme(ThemeMode.DARK)
        assertEquals(ThemeMode.LIGHT, restored.uiState.value.theme)
        assertEquals(Screen.STICKS, restored.uiState.value.screen)
    }
}

private class FakeNativeGateway : NativeGateway {
    val calls = mutableListOf<String>()
    var ip = "192.168.1.20"
    var ab = false
    var xy = false
    var swap = false
    var mappingMode = 0
    var rightMode = 0
    var manualDisableC = false
    var leftY = false
    var rightY = false
    var leftRange = 1000
    var rightRange = 1000
    var saves = 0
    var capturedTarget: Int? = null
    var resolved: Pair<Boolean, Int>? = null
    val defaultMappings = listOf(0, 1, 2, 3, 8, 9, 4, 5, 6, 7, -1, -1, 11, 12, 13, 14, 10, -1)
    val mappings = defaultMappings.toMutableList()
    var savedCustomMappings: List<Int>? = null
    var resetReturnsSimple = false

    override fun saveIPAddress(input: String): String { calls += "ip:$input"; ip = input; return "Saved Successfully." }
    override fun getCfgIP(): String { calls += "getIp"; return ip }
    override fun setInvertAB(flg: Boolean) {
        calls += "invertAB:$flg"
        ab = flg
        mappings[0] = if (flg) 1 else 0
        mappings[1] = if (flg) 0 else 1
    }
    override fun getInvertAB() = ab
    override fun setInvertXY(flg: Boolean) {
        xy = flg
        mappings[2] = if (flg) 3 else 2
        mappings[3] = if (flg) 2 else 3
    }
    override fun getInvertXY() = xy
    override fun setKeyMapMode(mode: Int) {
        calls += "mappingMode:$mode"
        mappingMode = mode
        if (mode == 1) savedCustomMappings?.forEachIndexed { index, target -> mappings[index] = target }
    }
    override fun getKeyMapMode() = mappingMode
    override fun setSwapJoysticks(flg: Boolean) {
        if (swap != flg) {
            val oldLeft = leftRange
            leftRange = rightRange
            rightRange = oldLeft
            swap = flg
        }
    }
    override fun getSwapJoysticks() = swap
    override fun getKeyMapping(inputIdx: Int) = mappings[inputIdx]
    override fun enterKeyCapture(n3dsKeyIndex: Int) { capturedTarget = n3dsKeyIndex }
    override fun exitKeyCapture() { calls += "exitCapture"; capturedTarget = null }
    override fun resolveKeyConflict(accept: Boolean, sessionId: Int) { resolved = accept to sessionId; capturedTarget = null }
    override fun getCaptureSessionId() = 42
    override fun resetKeyMapping() {
        calls += "resetMappings"
        mappings.indices.forEach { mappings[it] = defaultMappings[it] }
        savedCustomMappings = mappings.toList()
        if (resetReturnsSimple) mappingMode = 0
    }
    override fun getInputKeyName(inputIdx: Int) = "Key $inputIdx"
    override fun setRightStickMode(mode: Int) { rightMode = mode }
    override fun getRightStickMode() = rightMode
    override fun setDisableCStick(disabled: Boolean) { manualDisableC = disabled }
    override fun getDisableCStick() = rightMode != 0 || manualDisableC
    override fun setInvertY(inverted: Boolean) { leftY = inverted }
    override fun getInvertY() = leftY
    override fun setInvertCppY(inverted: Boolean) { rightY = inverted }
    override fun getInvertCppY() = rightY
    override fun setStickRangePercent(tenths: Int) { leftRange = tenths }
    override fun getStickRangePercent() = leftRange
    override fun setCppRangePercent(tenths: Int) { rightRange = tenths }
    override fun getCppRangePercent() = rightRange
    override fun saveInputSettings() { saves++; calls += "saveRanges" }
    override fun selectKeyMapping(n3dsTarget: Int, physicalIndex: Int) { calls += "selectMapping:$n3dsTarget:$physicalIndex" }
    override fun getInputMonitor(): String { calls += "monitor"; return "{}" }
}
