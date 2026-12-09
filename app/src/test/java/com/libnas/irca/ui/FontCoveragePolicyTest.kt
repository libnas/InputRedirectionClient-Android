package com.libnas.irca.ui

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class FontCoveragePolicyTest {
    @Test fun completeSystemFontKeepsTheSystemChoice() {
        val checked = mutableListOf<String>()
        assertFalse(requiresBundledFont("状态 AB", { checked += it; true }))
        assertEquals(listOf("状", "态", "A", "B"), checked)
    }

    @Test fun missingRequiredCharacterSelectsTheBundledFont() {
        assertTrue(requiresBundledFont("状态 AB") { it != "态" })
    }

    @Test fun glyphsAreCheckedAsCodePointsWithoutDuplicateWork() {
        val checked = mutableListOf<String>()
        assertFalse(requiresBundledFont("中中A\uD83C\uDFAE\uD83C\uDFAE") { checked += it; true })
        assertEquals(listOf("中", "A", "\uD83C\uDFAE"), checked)
    }

    @Test fun layoutWhitespaceAndFormattingDoNotRequireFontGlyphs() {
        val checked = mutableListOf<String>()
        assertFalse(requiresBundledFont(" \n\t\r\u200DA") { checked += it; true })
        assertEquals(listOf("A"), checked)
    }

    @Test fun emptyProbeKeepsTheSystemFontWithoutQueryingIt() {
        assertFalse(requiresBundledFont("") { error("No glyph query expected") })
    }

    @Test fun detectionStopsAtTheFirstMissingCodePoint() {
        val checked = mutableListOf<String>()
        assertTrue(requiresBundledFont("ABC") { checked += it; it != "B" })
        assertEquals(listOf("A", "B"), checked)
    }
}
