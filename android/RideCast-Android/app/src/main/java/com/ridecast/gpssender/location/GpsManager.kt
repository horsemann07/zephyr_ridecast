package com.ridecast.gpssender.location
import android.annotation.SuppressLint
import android.content.Context
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.os.Bundle
import android.os.Looper
import com.ridecast.gpssender.model.Fix

class GpsManager(context: Context) {
    private val manager=context.getSystemService(LocationManager::class.java)
    private var listener: LocationListener?=null
    @SuppressLint("MissingPermission")
    suspend fun start(interval:Long,onFix:(Fix)->Unit) {
        stop()
        check(manager.isProviderEnabled(LocationManager.GPS_PROVIDER)){"Enable phone location (GPS), then reconnect"}
        val cb=object:LocationListener {
            override fun onLocationChanged(l:Location) {
                if(listener!==this || !l.hasAccuracy() || !l.latitude.isFinite() || !l.longitude.isFinite()) return
                onFix(Fix(l.latitude,l.longitude,if(l.hasSpeed())l.speed.toDouble() else null,if(l.hasBearing())l.bearing.toDouble() else null,l.accuracy.toDouble(),l.elapsedRealtimeNanos/1_000_000))
            }
            override fun onProviderEnabled(provider:String) {}
            override fun onProviderDisabled(provider:String) {} // Existing GPS-age logic expires stale fixes.
            @Deprecated("Platform callback") override fun onStatusChanged(provider:String?,status:Int,extras:Bundle?) {}
        }
        listener=cb
        try { manager.requestLocationUpdates(LocationManager.GPS_PROVIDER,interval,0f,cb,Looper.getMainLooper()) }
        catch(e:Exception){stop();throw e}
    }
    fun stop(){listener?.let{manager.removeUpdates(it)};listener=null}
}
