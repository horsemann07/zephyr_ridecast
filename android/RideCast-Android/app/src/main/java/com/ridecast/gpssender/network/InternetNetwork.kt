package com.ridecast.gpssender.network

import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.util.Log
import java.io.Closeable
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.atomic.AtomicReference
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.delay
import kotlinx.coroutines.withTimeoutOrNull

/** Select a validated internet network for HTTP only. Never bind the app process. */
object InternetNetwork {
    private const val TAG = "RideCastNet"
    private fun usable(caps: NetworkCapabilities?): Boolean =
        caps != null && caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET) &&
            caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED)

    class Lease internal constructor(val connection: HttpURLConnection,
                                      private val release: () -> Unit) : Closeable {
        override fun close() {
            try { connection.disconnect() } finally { release() }
        }
    }

    /** Caller must close the lease, even after HTTP errors. Call from Dispatchers.IO. */
    suspend fun open(context: Context, url: URL): Lease {
        val cm = context.getSystemService(ConnectivityManager::class.java)
        val default = cm.activeNetwork
        val caps = default?.let { cm.getNetworkCapabilities(it) }
        // A working default connection (including a VPN) needs no cellular request.
        // An unvalidated RideCast AP is never selected for Internet traffic.
        if (default != null && usable(caps)) {
            val transport = if (caps?.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) == true) "CELLULAR" else "validated default"
            Log.d(TAG, "HTTPS via $transport: ${url.host}")
            return Lease(default.openConnection(url) as HttpURLConnection) {}
        }
        @Suppress("DEPRECATION")
        val alternate=cm.allNetworks.firstOrNull { usable(cm.getNetworkCapabilities(it)) && cm.getNetworkCapabilities(it)?.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR)==true }
        if (alternate != null) return Lease(alternate.openConnection(url) as HttpURLConnection) {}
        val ready = AtomicReference<Network?>(null)
        val unavailable = java.util.concurrent.atomic.AtomicBoolean(false)
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onCapabilitiesChanged(network: Network, capabilities: NetworkCapabilities) {
                if (usable(capabilities) && capabilities.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR)) {
                    ready.set(network)
                } else {
                    ready.updateAndGet { if (it == network) null else it }
                }
            }
            override fun onLost(network: Network) { ready.updateAndGet { if (it == network) null else it } }
            override fun onUnavailable() { unavailable.set(true) }
        }
        val request = NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_CELLULAR)
            .addCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        var registered = false
        var handedOff = false
        fun release() {
            if (registered) {
                registered = false
                runCatching { cm.unregisterNetworkCallback(callback) }
            }
        }
        try {
            cm.requestNetwork(request, callback)
            registered = true
            Log.d(TAG, "Requesting cellular internet")
            val network = withTimeoutOrNull(12000L) {
                var selected = ready.get()
                while (selected == null && !unavailable.get()) {
                    delay(150)
                    selected = ready.get()
                }
                selected
            } ?: throw IOException("Mobile internet unavailable. Keep SIM data enabled while connected to RideCast Wi-Fi.")
            currentCoroutineContext().ensureActive()
            val c = network.openConnection(url) as HttpURLConnection
            Log.d(TAG, "HTTPS via requested CELLULAR: ${url.host}")
            val lease = Lease(c, ::release)
            handedOff = true
            return lease
        } finally {
            if (!handedOff) release()
        }
    }
}
