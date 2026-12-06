package com.ridecast.gpssender.network

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.wifi.WifiManager
import android.net.wifi.WifiNetworkSpecifier
import android.os.Build
import android.os.Handler
import android.os.Looper
import kotlinx.coroutines.flow.MutableStateFlow

/** Local-only request; never binds the process or requests cellular. State mutations on main. */
object LocalVehicleWifi {
    val status = MutableStateFlow("Not requested · manual Wi-Fi available")
    val savedSsid = MutableStateFlow<String?>(null)
    val storageStatus = MutableStateFlow("")
    @Volatile var network: Network? = null; private set
    private var callback: ConnectivityManager.NetworkCallback? = null
    private val main = Handler(Looper.getMainLooper())
    private var retry: Runnable? = null
    private var foreground = false
    private var stopped = false
    private var attempted = false
    private var lossRetryUsed = false
    private var host = "192.168.4.1"

    private fun credentials(context: Context) = VehicleWifiCredentials(context)
    private fun read(context: Context): VehicleWifiCredentials.Profile? = try {
        credentials(context).read().also { savedSsid.value = it?.ssid; storageStatus.value = "" }
    } catch (_: Exception) {
        savedSsid.value = null; storageStatus.value = "Saved Wi-Fi unavailable. Forget it and enter the password again."; null
    }
    private fun permitted(c: Context): Boolean = Build.VERSION.SDK_INT >= 29 &&
        c.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED &&
        (Build.VERSION.SDK_INT < 33 || c.checkSelfPermission(Manifest.permission.NEARBY_WIFI_DEVICES) == PackageManager.PERMISSION_GRANTED)
    private fun ready(c: Context) = permitted(c) && runCatching { c.getSystemService(WifiManager::class.java).isWifiEnabled }.getOrDefault(false)
    private fun existingRoute(c: Context): Boolean {
        // Default vehicle endpoint is numeric. Do not perform DNS on the UI thread.
        if (!host.matches(Regex("[0-9.]+"))) return false
        return runCatching { WifiConnectionManager(c).find(host) != null }.getOrDefault(false)
    }
    fun foreground(context: Context, vehicleHost: String) {
        foreground = true; host = vehicleHost
        val c = context.applicationContext
        val profile = read(c) ?: return
        if (stopped || !credentials(c).autoEnabled() || !ready(c)) return
        if (callback != null && network == null && status.value.startsWith("Local Wi-Fi lost")) {
            scheduleLossRetry(c, profile); return
        }
        if (!attempted && callback == null && !existingRoute(c)) {
            attempted = true; request(c, profile)
        }
    }
    fun background() { foreground = false; cancelRetry() }
    /** Explicit Start after Stop may restore a saved local connection; manual disconnect stays respected. */
    fun resumeForStart(context: Context, vehicleHost: String) {
        if (stopped) { stopped = false; attempted = false }
        foreground(context, vehicleHost)
    }
    fun connectSaved(context: Context) {
        val c = context.applicationContext
        val profile = read(c) ?: return
        connect(c, profile.ssid, profile.password)
    }
    fun connect(context: Context, ssid: String, password: String) {
        val c = context.applicationContext
        if (!ready(c)) { status.value = "Enable Wi-Fi and grant permissions first"; return }
        stopped = false; attempted = true
        request(c, VehicleWifiCredentials.Profile(ssid, password))
    }
    private fun request(c: Context, profile: VehicleWifiCredentials.Profile, fromLoss: Boolean = false) {
        release(c)
        if (!fromLoss) lossRetryUsed = false
        val cm = c.getSystemService(ConnectivityManager::class.java)
        try {
            val specifier = WifiNetworkSpecifier.Builder().setSsid(profile.ssid).setWpa2Passphrase(profile.password).build()
            val request = NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET).setNetworkSpecifier(specifier).build()
            val cb = object : ConnectivityManager.NetworkCallback() {
                override fun onAvailable(n: Network) { main.post {
                    if (callback !== this) return@post
                    network = n; cancelRetry(); lossRetryUsed = false
                    // Only persist a profile after Android reports a successful connection.
                    try {
                        val vault = credentials(c)
                        val old = runCatching { vault.read() }.getOrNull()
                        if (old == null || old.ssid != profile.ssid || old.password != profile.password || !vault.autoEnabled()) vault.save(profile)
                        savedSsid.value = profile.ssid; storageStatus.value = ""
                    } catch (_: Exception) { storageStatus.value = "Connected, but Wi-Fi credentials could not be saved securely." }
                    status.value = "Local Wi-Fi connected"
                } }
                override fun onLost(n: Network) { main.post {
                    if (callback !== this || network != n) return@post
                    network = null; status.value = "Local Wi-Fi lost; waiting for reconnect"
                    scheduleLossRetry(c, profile)
                } }
                override fun onUnavailable() { main.post {
                    if (callback !== this) return@post
                    release(c)
                    // Android does not distinguish a declined prompt from timeout here.
                    // Do not loop consent dialogs; saved credentials remain available for one tap.
                    status.value = "Connection declined or unavailable; retry saved Wi-Fi or update password"
                } }
            }
            callback = cb; status.value = "Waiting for Android Wi-Fi approval"
            cm.requestNetwork(request, cb, 30000)
        } catch (e: Exception) { release(c); status.value = "Local Wi-Fi unavailable: ${e.javaClass.simpleName}" }
    }
    private fun scheduleLossRetry(c: Context, profile: VehicleWifiCredentials.Profile) {
        if (!foreground || stopped || lossRetryUsed || retry != null) return
        val task = Runnable {
            retry = null
            if (foreground && !stopped && network == null && callback != null && ready(c) && credentials(c).autoEnabled()) {
                lossRetryUsed = true; request(c, profile, fromLoss = true)
            }
        }
        retry = task; main.postDelayed(task, 5000L)
    }
    private fun cancelRetry() { retry?.let { main.removeCallbacks(it) }; retry = null }
    private fun release(c: Context) {
        cancelRetry()
        val cb = callback; callback = null; network = null
        if (cb != null) runCatching { c.getSystemService(ConnectivityManager::class.java).unregisterNetworkCallback(cb) }
    }
    /** Service Stop releases the request; credentials remain for a later explicit Start or new app process. */
    fun stop(context: Context) {
        stopped = true; attempted = true; release(context.applicationContext)
        status.value = "Not requested · manual Wi-Fi available"
    }
    /** User Disconnect/Cancel disables automatic requests, including across process restarts. */
    fun disconnect(context: Context) {
        stop(context)
        if (!runCatching { credentials(context).setAuto(false) }.getOrDefault(false)) storageStatus.value = "Could not save disconnect preference."
    }
    fun forget(context: Context) {
        stop(context)
        val ok = runCatching { credentials(context).forget() }.getOrDefault(false)
        savedSsid.value = null; storageStatus.value = if (ok) "" else "Could not fully erase saved Wi-Fi. Try Forget again."
    }
    fun internetStatus(context: Context): String {
        val cm = context.getSystemService(ConnectivityManager::class.java)
        val caps = cm.activeNetwork?.let { cm.getNetworkCapabilities(it) } ?: return "Default internet: no network"
        val type = when { caps.hasTransport(NetworkCapabilities.TRANSPORT_VPN) -> "VPN"; caps.hasTransport(NetworkCapabilities.TRANSPORT_CELLULAR) -> "SIM data"; caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) -> "Wi-Fi"; else -> "Other" }
        return "Default internet: $type · ${if (caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_VALIDATED)) "validated" else "not validated"}"
    }
}
