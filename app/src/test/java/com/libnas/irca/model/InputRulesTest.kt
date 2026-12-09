package com.libnas.irca.model

import org.junit.Assert.*
import org.junit.Test

class InputRulesTest {
    @Test fun acceptsFourDecimalIpv4Octets() {
        listOf("192.168.1.10", "127.0.0.1", "10.0.0.2", "255.255.255.255")
            .forEach { assertTrue(it, InputRules.isValidIpv4(it)) }
    }

    @Test fun rejectsInputsThatInetPtonCannotParse() {
        listOf("", "192.168.1", "192.168.1.2.", "192..1.2", "+1.2.3.4", "1.2.3.-1",
            "256.1.2.3", "1.2.3.4\n", " 1.2.3.4", "01.2.3.4", "１.2.3.4", "host.local")
            .forEach { assertFalse(it, InputRules.isValidIpv4(it)) }
    }

    @Test fun convertsPhysicalMappingToTargetSlotsAndRetainsUnmappedSlots() {
        val mappings = InputRules.targetMappings(listOf(2, 0, -1, 15, 99))
        assertEquals(17, mappings.size)
        assertEquals(1, mappings[0])
        assertEquals(0, mappings[2])
        assertEquals(3, mappings[15])
        assertEquals(-1, mappings[1])
    }

    @Test fun choosesFirstPhysicalKeyForDuplicateTargetLikeLegacyUi() {
        val mappings = InputRules.targetMappings(listOf(0, 0, 17, -1))
        assertEquals(0, mappings[0])
        assertEquals(-1, mappings[16])
    }
}
