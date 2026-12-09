package com.libnas.irca.model

object InputRules {
    /** Match inet_pton(AF_INET), used by the native transmitter. */
    fun isValidIpv4(value: String): Boolean {
        val parts = value.split('.')
        return parts.size == 4 && parts.all { part ->
            part.length in 1..3 && part.all { it in '0'..'9' } &&
                (part.length == 1 || part.first() != '0') && part.toInt() <= 255
        }
    }

    fun targetMappings(physicalMappings: List<Int>): List<Int> =
        List(17) { target -> physicalMappings.indexOf(target) }
}
