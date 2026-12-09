package com.libnas.irca.model

import com.libnas.irca.model.LocalInterfacePolicy.Observation
import org.junit.Assert.assertEquals
import org.junit.Test

class LocalInterfacePolicyTest {
    @Test fun cellularOnlyHasNoAllowedInterface() {
        assertAllowed(emptySet(), listOf("lo", "rmnet_data0"),
            Observation("rmnet_data0", cellular = true))
    }

    @Test fun cellularCannotMasqueradeAsEthernetByInterfaceName() {
        assertAllowed(emptySet(), listOf("eth0"), Observation("eth0", cellular = true))
    }

    @Test fun knownCellularInterfaceIsBlockedEvenWithAWifiNameOrWifiCapability() {
        assertAllowed(emptySet(), listOf("wlan0"),
            Observation("wlan0", wifi = true, cellular = true))
    }

    @Test fun wifiDoesNotNeedInternetOrValidationCapabilities() {
        assertAllowed(setOf("wlan0"), listOf("wlan0"), Observation("wlan0", wifi = true))
    }

    @Test fun positivelyIdentifiedWifiAndEthernetCanUseAnyActualInterfaceName() {
        assertAllowed(setOf("wlan0", "eth0", "lan_adapter"), listOf("wlan0", "eth0", "lan_adapter"),
            Observation("wlan0", wifi = true), Observation("eth0", ethernet = true),
            Observation("lan_adapter", ethernet = true))
    }

    @Test fun actualTetheredInterfacesDoNotNeedWifiNamesOrAConnectivityManagerNetwork() {
        val hotspotNames = setOf("br0", "usb0", "ap_br_wlan1")
        assertAllowed(hotspotNames, hotspotNames.toList() + "rmnet_data0",
            Observation("rmnet_data0", cellular = true), tethered = hotspotNames)
    }

    @Test fun unknownNamesAreNeverProofOfALocalInterface() {
        assertAllowed(emptySet(), listOf("eth0", "usb0", "rndis0", "br0", "tun0", "v4-rmnet_data0",
            "wlan0", "wifi0", "ap0", "swlan0", "softap0", "ap_br_wlan1"))
    }

    @Test fun vpnCannotBeAllowedByItsUnderlyingWifiOrEthernetCapabilities() {
        assertAllowed(emptySet(), listOf("wlan0", "eth0"),
            Observation("wlan0", wifi = true, vpn = true),
            Observation("eth0", ethernet = true, vpn = true), tethered = setOf("wlan0", "eth0"))
    }

    @Test fun cellularObservationOverridesAnotherWifiObservationOfTheSameInterface() {
        val wifi = Observation("wlan0", wifi = true)
        val cellular = Observation("wlan0", cellular = true)
        assertAllowed(emptySet(), listOf("wlan0"), wifi, cellular)
        assertAllowed(emptySet(), listOf("wlan0"), cellular, wifi)
    }

    @Test fun missingCapabilitiesOverrideWifiAndActualTetheringState() {
        val wifi = Observation("wlan0", wifi = true)
        val unknown = Observation("wlan0", capabilitiesKnown = false)
        assertAllowed(emptySet(), listOf("wlan0", "ap0"), wifi, unknown,
            Observation("ap0", capabilitiesKnown = false), tethered = setOf("wlan0", "ap0"))
        assertAllowed(emptySet(), listOf("wlan0"), unknown, wifi)
    }

    @Test fun observedUnsupportedTransportIsNotAllowedByItsName() {
        assertAllowed(emptySet(), listOf("ap0"), Observation("ap0"))
    }

    @Test fun onlyUpDeviceInterfacesAreReturned() {
        assertAllowed(setOf("wlan1"), listOf("wlan1"),
            Observation("wlan0", wifi = true), Observation("eth0", ethernet = true),
            tethered = setOf("wlan1", "br0"))
    }

    @Test fun knownCellularInterfacesOverrideAnExplicitTetheringList() {
        assertAllowed(emptySet(), listOf("br0", "wlan0"),
            Observation("br0", cellular = true), Observation("wlan0", cellular = true),
            tethered = setOf("br0", "wlan0"))
    }

    @Test fun anExplicitLocalOnlyInterfaceDoesNotNeedInternetTransportCapabilities() {
        assertAllowed(setOf("usb0"), listOf("usb0"), Observation("usb0"), tethered = setOf("usb0"))
    }

    private fun assertAllowed(expected: Set<String>, upNames: List<String>, vararg observations: Observation,
                              tethered: Collection<String> = emptySet()) {
        assertEquals(expected, LocalInterfacePolicy.allowedInterfaces(upNames, observations.toList(), tethered).toSet())
    }
}
