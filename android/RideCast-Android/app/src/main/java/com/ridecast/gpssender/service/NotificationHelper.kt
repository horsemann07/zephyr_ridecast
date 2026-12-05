package com.ridecast.gpssender.service

import android.app.*
import android.content.Context
import android.content.Intent
import androidx.core.app.NotificationCompat
import com.ridecast.gpssender.MainActivity
import com.ridecast.gpssender.R
import com.ridecast.gpssender.model.RideState
import java.util.Locale

object NotificationHelper {
    const val ID = 4242
    private const val CHANNEL = "ridecast_stream"
    fun createChannel(context: Context) {
        context.getSystemService(NotificationManager::class.java).createNotificationChannel(NotificationChannel(CHANNEL,"RideCast streaming",NotificationManager.IMPORTANCE_LOW))
    }
    fun build(context: Context, state: RideState): Notification {
        val open = PendingIntent.getActivity(context,0,Intent(context,MainActivity::class.java),PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        val stop = PendingIntent.getService(context,1,Intent(context,GpsTcpService::class.java).setAction(GpsTcpService.STOP),PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        val speed = if (state.fresh) state.fix?.speedMps?.let { String.format(Locale.US,"%.0f km/h",it*3.6) } ?: "Speed unavailable" else "Waiting for GPS"
        return NotificationCompat.Builder(context,CHANNEL).setSmallIcon(R.drawable.ic_stream).setContentTitle(if(state.healthy) "RideCast streaming active" else "RideCast session active")
            .setContentText("$speed · TCP ${state.tcp} · ACK ${state.ack}")
            .setContentIntent(open).setOngoing(true).setOnlyAlertOnce(true).setPriority(NotificationCompat.PRIORITY_LOW)
            .setVisibility(NotificationCompat.VISIBILITY_PRIVATE).addAction(R.drawable.ic_stream,"Stop streaming",stop).build()
    }
}
