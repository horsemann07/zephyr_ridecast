package com.ridecast.gpssender.location

import android.annotation.SuppressLint
import android.content.Context
import android.os.Looper
import com.google.android.gms.location.*
import com.ridecast.gpssender.model.Fix
import kotlinx.coroutines.tasks.await

class GpsManager(context: Context) {
    private val client = LocationServices.getFusedLocationProviderClient(context)
    private var callback: LocationCallback? = null
    @SuppressLint("MissingPermission")
    suspend fun start(interval: Long, onFix: (Fix) -> Unit) {
        val cb = object : LocationCallback() {
            override fun onLocationResult(result: LocationResult) {
                val l = result.lastLocation ?: return
                if (!l.hasAccuracy()) return
                onFix(Fix(l.latitude,l.longitude,if(l.hasSpeed()) l.speed.toDouble() else null,if(l.hasBearing()) l.bearing.toDouble() else null,l.accuracy.toDouble(),l.elapsedRealtimeNanos/1_000_000))
            }
        }
        callback = cb
        client.requestLocationUpdates(LocationRequest.Builder(Priority.PRIORITY_HIGH_ACCURACY, interval).setMinUpdateIntervalMillis(interval).setMaxUpdateDelayMillis(0).build(),cb,Looper.getMainLooper()).await()
    }
    fun stop() { callback?.let { client.removeLocationUpdates(it) }; callback = null }
}
