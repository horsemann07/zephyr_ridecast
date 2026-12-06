package com.ridecast.gpssender.network

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import java.net.Inet4Address
import java.net.InetAddress

data class WifiRoute(val network: Network, val localIp: String)
class WifiConnectionManager(context: Context) {
    private val manager = context.getSystemService(ConnectivityManager::class.java)
    @Suppress("DEPRECATION")
    fun find(host: String): WifiRoute? {
        val address = InetAddress.getByName(host)
        val local=LocalVehicleWifi.network
        val candidates=if(local!=null) listOf(local) else manager.allNetworks.toList()
        return candidates.firstNotNullOfOrNull { network ->
            val caps = manager.getNetworkCapabilities(network) ?: return@firstNotNullOfOrNull null
            if (!caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) return@firstNotNullOfOrNull null
            val props = manager.getLinkProperties(network) ?: return@firstNotNullOfOrNull null
            if (props.routes.none { it.destination.prefixLength > 0 && it.destination.contains(address) }) return@firstNotNullOfOrNull null
            val local = props.linkAddresses.firstOrNull { it.address is Inet4Address } ?: return@firstNotNullOfOrNull null
            WifiRoute(network, local.address.hostAddress ?: "—")
        }
    }
}
