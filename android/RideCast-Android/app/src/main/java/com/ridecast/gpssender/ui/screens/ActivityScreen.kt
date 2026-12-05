package com.ridecast.gpssender.ui.screens

import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ridecast.gpssender.model.RideState
import com.ridecast.gpssender.ui.*
import com.ridecast.gpssender.ui.components.*
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

@Composable fun ActivityScreen(state: RideState, clear: () -> Unit, share: () -> Unit) {
    var tab by rememberSaveable { mutableIntStateOf(0) }
    Row(horizontalArrangement=Arrangement.spacedBy(8.dp)) { listOf("Telemetry","Logs","Stats").forEachIndexed { i,t -> FilterChip(selected=tab==i,onClick={tab=i},label={Text(t)},modifier=Modifier.weight(1f)) } }
    when(tab) {
        0 -> Tile { Section("Real-time telemetry"); val f=state.fix.takeIf { state.fresh }; Detail("Speed",fmt(f?.speedMps?.times(3.6))+" km/h"); Detail("Latitude",fmt(f?.latitude,7)); Detail("Longitude",fmt(f?.longitude,7)); Detail("GPS course",fmt(f?.bearing)+"°"); Detail("Accuracy",fmt(f?.accuracyM)+" m"); Detail("Fix state",if(state.fresh) "Fresh" else "Unavailable / stale"); Label("GPS course is direction of movement, not compass orientation.") }
        1 -> { Row(horizontalArrangement=Arrangement.spacedBy(8.dp)) { OutlinedButton(clear,Modifier.weight(1f)) { Text("Clear") }; Button(share,Modifier.weight(1f)) { Text("Share logs") } }; Label("Newest first · last 250 events · sharing includes coordinates."); if(state.events.isEmpty()) Tile { Text("No events yet. Start a session.") }; val fmt=remember { SimpleDateFormat("HH:mm:ss.SSS",Locale.US) }; state.events.forEach { e -> Tile { Row(horizontalArrangement=Arrangement.spacedBy(8.dp)) { Status(e.tag,when(e.tag){"ERR"->Red;"RX"->Green;"TX"->BurntOrange;else->Muted}); Label(fmt.format(Date(e.at))) }; Text(e.message,fontFamily=FontFamily.Monospace,fontSize=12.sp) } } }
        2 -> Tile { Section("Session statistics"); Detail("Packets written",state.sent.toString()); Detail("Acknowledged",state.ack.toString(),Green); Detail("Failed transactions",state.failed.toString(),Red); Detail("Reconnect attempts",state.reconnects.toString()); Detail("Last ACK RTT",state.rttMs?.let { "$it ms" } ?: "—"); Label("Counters reset on a new session. Failed transactions may include write errors; they are not a measured wireless packet loss rate.") }
    }
}
