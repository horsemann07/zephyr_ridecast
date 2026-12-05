package com.ridecast.gpssender.navigation

import android.content.Context
import com.ridecast.gpssender.network.WifiConnectionManager
import java.net.InetSocketAddress
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.runInterruptible

/** A separate Wi-Fi-bound socket, independent of the GPS TCP client. */
class MapTransferService(private val context: Context) {
    suspend fun send(host: String, jpeg: ByteArray, geo: GeoFrame? = null, cancellation: MapIoCancellation = MapIoCancellation(), report: (String)->Unit = {}): Long = runInterruptible(Dispatchers.IO) {
        val start=android.os.SystemClock.elapsedRealtime()
        val route=WifiConnectionManager(context).find(host) ?: throw MapStageException("Join RideCast Wi-Fi first")
        route.network.socketFactory.createSocket().use { socket ->
            try {
            cancellation.attach { socket.close() }
            cancellation.check()
            report("Connecting to $host:${MapWire.PORT}")
            socket.connect(InetSocketAddress(host,MapWire.PORT),3000)
            report("Map TCP connected")
            socket.soTimeout=18000
            socket.tcpNoDelay=true
            cancellation.check()
            socket.getOutputStream().apply { write(MapWire.header(jpeg,geo));write(jpeg);flush() }
            report("JPEG transmitted: ${jpeg.size} bytes; waiting for H7 ACK")
            // Read a bounded ASCII response. OK = H7 validated and installed the source.
            val response=StringBuilder()
            val input=socket.getInputStream()
            while(response.length<96) {
                val ch=input.read()
                if(ch<0 || ch==10) break
                response.append(ch.toChar())
            }
            if(response.toString().trim()!="OK") throw MapStageException("No OK ACK: map rejected or H7 unavailable")
            report("H7 ACK: OK")
            } finally { cancellation.detach() }
        }
        android.os.SystemClock.elapsedRealtime()-start
    }
}
