package com.libnas.irca.model

/** Existing JNI surface. MainActivity owns the native GameActivity lifetime. */
interface NativeGateway {
    fun saveIPAddress(input: String): String
    fun getCfgIP(): String
    fun setInvertAB(flg: Boolean)
    fun getInvertAB(): Boolean
    fun setInvertXY(flg: Boolean)
    fun getInvertXY(): Boolean
    fun setKeyMapMode(mode: Int)
    fun getKeyMapMode(): Int
    fun setSwapJoysticks(flg: Boolean)
    fun getSwapJoysticks(): Boolean
    fun getKeyMapping(inputIdx: Int): Int
    fun enterKeyCapture(n3dsKeyIndex: Int)
    fun exitKeyCapture()
    fun resolveKeyConflict(accept: Boolean, sessionId: Int)
    fun getCaptureSessionId(): Int
    fun resetKeyMapping()
    fun getInputKeyName(inputIdx: Int): String
    fun setRightStickMode(mode: Int)
    fun getRightStickMode(): Int
    fun setDisableCStick(disabled: Boolean)
    fun getDisableCStick(): Boolean
    fun setInvertY(inverted: Boolean)
    fun getInvertY(): Boolean
    fun setInvertCppY(inverted: Boolean)
    fun getInvertCppY(): Boolean
    fun setStickRangePercent(tenths: Int)
    fun getStickRangePercent(): Int
    fun setCppRangePercent(tenths: Int)
    fun getCppRangePercent(): Int
    fun saveInputSettings()
    fun selectKeyMapping(n3dsTarget: Int, physicalIndex: Int)
    fun getInputMonitor(): String
}
