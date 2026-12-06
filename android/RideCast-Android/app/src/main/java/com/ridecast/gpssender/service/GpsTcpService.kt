package com.ridecast.gpssender.service

import android.app.NotificationManager
import android.app.Service
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.IBinder
import android.os.SystemClock
import androidx.core.app.ServiceCompat
import com.ridecast.gpssender.data.RideCastRepository as Repo
import com.ridecast.gpssender.data.SettingsRepository
import com.ridecast.gpssender.location.GpsManager
import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.network.*
import com.ridecast.gpssender.protocol.Loc1Protocol
import kotlinx.coroutines.*
import com.ridecast.gpssender.navigation.v13.NavSession
import kotlinx.coroutines.flow.first

class GpsTcpService : Service() {
    companion object { const val START = "ridecast.START"; const val STOP = "ridecast.STOP" }
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private val tcp = TcpClient()
    private lateinit var gps: GpsManager
    private var session: Job? = null
    override fun onCreate() { super.onCreate(); gps = GpsManager(this); NotificationHelper.createChannel(this) }
    override fun onBind(intent: Intent?): IBinder? = null
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action != START) { stopSelf(); return START_NOT_STICKY }
        if (session?.isActive == true) return START_NOT_STICKY
        Repo.start()
        try { ServiceCompat.startForeground(this,NotificationHelper.ID,NotificationHelper.build(this,Repo.state.value),ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION) }
        catch(e: Exception) { Repo.log("ERR",e.message ?: "Cannot start location service"); Repo.update { it.copy(error="Location service permission or startup failed") }; stopSelf(); return START_NOT_STICKY }
        com.ridecast.gpssender.infotainment.PhoneHub.start(this)
        session = scope.launch {
            try {
                val settings = SettingsRepository(applicationContext).settings.first()
                gps.start(settings.intervalMs) { fix -> if (Repo.state.value.running) Repo.update { it.copy(fix=fix,fixAgeMs=fix.age(SystemClock.elapsedRealtime())) } }
                Repo.log("GPS","Location updates requested")
                coroutineScope {
                    launch {
                        while (isActive) {
                            Repo.update { it.copy(fixAgeMs=it.fix?.age(SystemClock.elapsedRealtime()) ?: Long.MAX_VALUE) }
                            getSystemService(NotificationManager::class.java).notify(NotificationHelper.ID,NotificationHelper.build(this@GpsTcpService,Repo.state.value))
                            delay(1000)
                        }
                    }
                    launch { stream(settings) }.join()
                    coroutineContext.cancelChildren()
                }
            } catch(e: CancellationException) { throw e }
            catch(e: Exception) { Repo.log("ERR",e.message ?: "Service error"); Repo.update { it.copy(error=e.message ?: "Service error") } }
            finally { stopSelf() }
        }
        return START_NOT_STICKY
    }
    private suspend fun stream(s: Settings) {
        val wifi = WifiConnectionManager(this)
        var backoff = 1000L
        var previousRoute: WifiRoute? = null
        var connected = false
        var wasConnected = false
        var waiting = false
        var navWasSent = false
        while (currentCoroutineContext().isActive) {
            val route = withContext(Dispatchers.IO) { wifi.find(s.host) }
            if (route == null) {
                if (connected || !waiting) Repo.log("WIFI","Waiting for Wi-Fi route to ${s.host}; use Connect screen")
                tcp.close(); connected=false; previousRoute=null; waiting=true
                Repo.update { it.copy(wifi=Link.WAITING,tcp=Link.WAITING,localIp="—",lastAckAt=null,rttMs=null,error="No Wi-Fi route to ESP") }
                if(wasConnected && !s.autoReconnect) return
                delay(1000); continue
            }
            waiting=false
            Repo.update { it.copy(wifi=Link.CONNECTED,localIp=route.localIp) }
            if (route.network != previousRoute?.network) { tcp.close(); connected=false; previousRoute=route; Repo.log("WIFI","Local IP ${route.localIp}") }
            try {
                if (!connected) {
                    Repo.update { it.copy(tcp=Link.CONNECTING,lastAckAt=null,rttMs=null,error=null) }
                    withContext(Dispatchers.IO) { tcp.connect(route.network,s.host,s.port) }
                    connected=true; wasConnected=true
                    Repo.update { it.copy(tcp=Link.CONNECTED,error=null) }
                    Repo.log("TCP","Connected to ${s.host}:${s.port}")
                }
                val fix = Repo.state.value.fix
                if (fix != null && fix.age(SystemClock.elapsedRealtime()) <= 3000) {
                    val line = try { Loc1Protocol.encode(fix,SystemClock.elapsedRealtime()) } catch(e: IllegalArgumentException) {
                        Repo.update { it.copy(error=e.message ?: "Invalid GPS fix") }; Repo.log("GPS",e.message ?: "Invalid fix"); delay(s.intervalMs); continue
                    }
                    val begin = SystemClock.elapsedRealtime()
                    try {
                        withContext(Dispatchers.IO) { tcp.send(line) { Repo.update { it.copy(sent=it.sent+1) }; Repo.log("TX",line.trimEnd()) } }
                    } catch(e: CancellationException) { throw e }
                    catch(e: Exception) { Repo.update { it.copy(failed=it.failed+1) }; throw e }
                    val rtt = SystemClock.elapsedRealtime()-begin
                    Repo.update { it.copy(ack=it.ack+1,lastAckAt=System.currentTimeMillis(),rttMs=rtt,error=null) }
                    Repo.log("RX","OK · ${rtt} ms")
                    backoff=1000
                }
                // Send NAV even during a GPS gap, including one idle message on Stop.
                val nav=NavSession.wireLine()
                val activeNav=nav != "NAV1,0,0,0,0,0\n"
                if(activeNav || navWasSent) {
                    val accepted=withContext(Dispatchers.IO){tcp.sendNavigation(nav)}
                    NavSession.reportAck(accepted)
                    navWasSent=activeNav || !accepted
                }
                delay(s.intervalMs)
            } catch(e: CancellationException) { throw e }
            catch(e: Exception) {
                connected=false; tcp.close()
                val message = e.message ?: e.javaClass.simpleName
                Repo.update { it.copy(tcp=if(s.autoReconnect) Link.RETRYING else Link.ERROR,error=message,lastAckAt=null,rttMs=null,reconnects=it.reconnects+if(s.autoReconnect) 1 else 0) }
                Repo.log("ERR",message)
                if(!s.autoReconnect) return
                delay(backoff); backoff=(backoff*2).coerceAtMost(15000)
            }
        }
    }
    override fun onDestroy() {
        LocalVehicleWifi.stop(this)
        com.ridecast.gpssender.infotainment.PhoneHub.stop()
        NavSession.stop()
        scope.cancel(); tcp.shutdown(); gps.stop(); Repo.stop(); Repo.log("SYS","Streaming session stopped")
        ServiceCompat.stopForeground(this,ServiceCompat.STOP_FOREGROUND_REMOVE); super.onDestroy()
    }
}
