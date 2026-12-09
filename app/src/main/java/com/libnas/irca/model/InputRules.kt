package com.libnas.irca.model

object InputRules {
    const val PHYSICAL_INPUT_COUNT = 18
    const val OUTPUT_KEY_COUNT = 16
    val selectablePhysicalInputs: List<Int> = (-1 until PHYSICAL_INPUT_COUNT).toList()
    val mappableTargetIndices: List<Int> = (0..9) + (11..14)

    fun isSelectablePhysicalInput(index: Int): Boolean = index in selectablePhysicalInputs

    /** Match inet_pton(AF_INET), used by the native transmitter. */
    fun isValidIpv4(value: String): Boolean {
        val parts = value.split('.')
        return parts.size == 4 && parts.all { part ->
            part.length in 1..3 && part.all { it in '0'..'9' } &&
                (part.length == 1 || part.first() != '0') && part.toInt() <= 255
        }
    }

    fun targetMappings(physicalMappings: List<Int>): List<Int> {
        val sources = physicalMappings.take(PHYSICAL_INPUT_COUNT)
        return List(OUTPUT_KEY_COUNT) { target -> sources.indexOf(target) }
    }
}
