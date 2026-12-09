package com.libnas.irca.model

enum class ThemeMode { SYSTEM, LIGHT, DARK }
enum class Screen { STATUS, MAPPING, STICKS }
enum class Setting {
    INVERT_AB, INVERT_XY, SWAP_STICKS, DISABLE_C, INVERT_Y, INVERT_CPP_Y
}

data class CaptureConflict(
    val targetName: String,
    val physicalName: String,
    val otherTargetName: String,
    val sessionId: Int,
    val special: Boolean
)

data class ClientUiState(
    val ready: Boolean = false,
    val ip: String = "",
    val invertAB: Boolean = false,
    val invertXY: Boolean = false,
    val swapJoysticks: Boolean = false,
    val keyMapMode: Int = 0,
    val mappings: List<Int> = List(InputRules.OUTPUT_KEY_COUNT) { -1 },
    val physicalNames: List<String> = emptyList(),
    val rightStickMode: Int = 0,
    val disableCStick: Boolean = false,
    val invertY: Boolean = false,
    val invertCppY: Boolean = false,
    val stickRangePercent: Int = 1000,
    val cppRangePercent: Int = 1000,
    val captureTarget: Int? = null,
    val conflict: CaptureConflict? = null,
    val ipError: Boolean = false,
    val saveError: Boolean = false,
    val ipSaved: Boolean = false,
    val pending: Boolean = false,
    val theme: ThemeMode = ThemeMode.SYSTEM,
    val screen: Screen = Screen.STATUS
)

data class MonitorState(
    val lastButton: String = "—",
    val lastAxis: String = "—",
    val held: String = "—",
    val sent: String = "—",
    val leftX: Float = 0f,
    val leftY: Float = 0f,
    val rightX: Float = 0f,
    val rightY: Float = 0f
)
