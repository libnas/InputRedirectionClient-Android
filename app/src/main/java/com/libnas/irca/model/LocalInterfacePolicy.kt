package com.libnas.irca.model

/** Select local interfaces without allowing Android's default cellular or VPN route. */
object LocalInterfacePolicy {
    data class Observation(
        val interfaceName: String,
        val capabilitiesKnown: Boolean = true,
        val wifi: Boolean = false,
        val ethernet: Boolean = false,
        val cellular: Boolean = false,
        val vpn: Boolean = false
    )

    fun allowedInterfaces(upInterfaceNames: Collection<String>, observations: Collection<Observation>,
                          tetheredInterfaceNames: Collection<String> = emptyList()): List<String> {
        val blocked = observations.filter {
            !it.capabilitiesKnown || it.cellular || it.vpn
        }.mapTo(mutableSetOf()) { it.interfaceName }
        val local = observations.filter {
            it.capabilitiesKnown && !it.cellular && !it.vpn && (it.wifi || it.ethernet)
        }.mapTo(mutableSetOf()) { it.interfaceName }

        val tethered = tetheredInterfaceNames.toSet()
        return upInterfaceNames.filter { name ->
            name !in blocked && (name in local || name in tethered)
        }.distinct().sorted()
    }
}
