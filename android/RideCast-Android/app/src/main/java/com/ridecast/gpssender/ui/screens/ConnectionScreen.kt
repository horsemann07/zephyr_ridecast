package com.ridecast.gpssender.ui.screens

import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.ui.*
import com.ridecast.gpssender.ui.components.*

@Composable fun ConnectionScreen(state: RideState, settings: Settings, wifi: () -> Unit, start: () -> Unit, stop: () -> Unit) {
    Tile { Section("Wi-Fi network"); Status(state.wifi.name,linkColor(state.wifi)); Detail("Phone IP",state.localIp); Detail("ESP address",settings.host); Text("Join the RideCast Wi-Fi AP in Android settings. Keep the connection even if Android reports no internet.",color=Muted); OutlinedButton(wifi,Modifier.fillMaxWidth()) { Text("Open Wi-Fi settings") } }
    Tile { Section("TCP · LOC1"); Status(state.tcp.name,linkColor(state.tcp)); Detail("Remote","${settings.host}:${settings.port}"); Detail("Last ACK",if(state.lastAckAt!=null) "OK" else "—",if(state.lastAckAt!=null) Green else Muted); Detail("Round trip",state.rttMs?.let { "$it ms" } ?: "—"); Detail("Auto reconnect",if(settings.autoReconnect) "Enabled" else "Disabled") }
    Tile { Section("Connection stages"); val stages=listOf("Wi-Fi route" to (state.wifi==Link.CONNECTED),"Phone IP assigned" to (state.localIp!="—"),"TCP connected" to (state.tcp==Link.CONNECTED),"Fresh GPS fix" to state.fresh,"LOC1 transmitted" to (state.sent>0),"ACK received on current connection" to (state.lastAckAt!=null)); stages.forEach { (name,ok) -> Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) { Text(name,Modifier.weight(1f)); Text(if(ok) "✓" else "—",color=if(ok) Green else Muted) } } }
    state.error?.let { Text(it,color=Amber) }
    if(state.running) OutlinedButton(stop,Modifier.fillMaxWidth()) { Text("Stop session",color=Red) } else Button(start,Modifier.fillMaxWidth()) { Text("Connect & start streaming") }
    Label("If auto reconnect is enabled, the service retries TCP and resumes when the Wi-Fi route returns. To restart manually, stop and start the session.")
}
