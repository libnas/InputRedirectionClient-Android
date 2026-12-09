package com.libnas.irca.model

import android.content.Context
import android.content.IntentFilter
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import java.net.NetworkInterface

/** Snapshot public network state; a failed query always produces an empty allowlist. */
class LocalInterfaceDiscovery(context: Context) {
    private val applicationContext = context.applicationContext
    private val connectivity = applicationContext.getSystemService(ConnectivityManager::class.java)

    @Suppress("DEPRECATION") // Poll all networks, including Wi-Fi without validated internet access.
    fun allowedInterfaces(): Array<String> {
        val manager = connectivity ?: return emptyArray()
        return try {
            val upNames = NetworkInterface.getNetworkInterfaces()?.toList().orEmpty()
                .filter { it.isUp }.map { it.name }
            val observations = manager.allNetworks.mapNotNull { network ->
                val name = manager.getLinkProperties(network)?.interfaceName ?: return@mapNotNull null
                val capabilities = manager.getNetworkCapabilities(network)
                LocalInterfacePolicy.Observation(
                    interfaceName = name,
                    capabilitiesKnown = capabilities != null,
                    wifi = capabilities?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true,
                    ethernet = capabilities?.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET) == true,
                    cellular = capabilities?.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) == true,
                    vpn = capabilities?.hasTransport(NetworkCapabilities.TRANSPORT_VPN) == true
                )
            }
            LocalInterfacePolicy.allowedInterfaces(upNames, observations, tetheredInterfaces()).toTypedArray()
        } catch (_: Exception) {
            // Do not retain a stale permission decision if the system snapshot is unavailable.
            emptyArray()
        }
    }

    private fun tetheredInterfaces(): Set<String> {
        return try {
            // AOSP protects this system action from app senders. A null receiver only reads
            // the current sticky state; it registers no receiver and needs no cleanup.
            val action = "android.net.conn.TETHER_STATE_CHANGED"
            val state = applicationContext.registerReceiver(null, IntentFilter(action)) ?: return emptySet()
            if (state.action != action) return emptySet()
            (state.getStringArrayListExtra("tetherArray").orEmpty() +
                state.getStringArrayListExtra("android.net.extra.ACTIVE_LOCAL_ONLY").orEmpty()).toSet()
        } catch (_: Exception) {
            // Some devices omit tethering state. Explicitly known Wi-Fi/Ethernet still work.
            emptySet()
        }
    }
}
