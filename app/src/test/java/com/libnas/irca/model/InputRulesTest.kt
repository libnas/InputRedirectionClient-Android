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
        val mappings = InputRules.targetMappings(listOf(2, 0, -1, 14, 99))
        assertEquals(16, mappings.size)
        assertEquals(1, mappings[0])
        assertEquals(0, mappings[2])
        assertEquals(3, mappings[14])
        assertEquals(-1, mappings[1])
    }

    @Test fun choosesFirstPhysicalKeyForDuplicateTargetLikeLegacyUi() {
        val mappings = InputRules.targetMappings(listOf(0, 0, 16, -1))
        assertEquals(0, mappings[0])
        assertEquals(-1, mappings[15])
    }

    @Test fun compactPhysicalAndOutputIndicesHaveNoUnusedSlots() {
        val physical = MutableList(18) { -1 }
        physical[16] = 10
        physical[17] = 15
        physical[12] = 11
        physical[15] = 14
        val mappings = InputRules.targetMappings(physical)
        assertEquals(16, mappings.size)
        assertEquals(16, mappings[10])
        assertEquals(17, mappings[15])
        assertEquals(12, mappings[11])
        assertEquals(15, mappings[14])
    }

    @Test fun physicalInputChoicesContainEachCompactIndexAndNone() {
        assertEquals((-1..17).toList(), InputRules.selectablePhysicalInputs)
        assertTrue(InputRules.isSelectablePhysicalInput(-1))
        assertTrue(InputRules.isSelectablePhysicalInput(16))
        assertTrue(InputRules.isSelectablePhysicalInput(17))
        assertFalse(InputRules.isSelectablePhysicalInput(18))
        assertFalse(InputRules.isSelectablePhysicalInput(-2))
        assertFalse(InputRules.isSelectablePhysicalInput(19))
    }
}
