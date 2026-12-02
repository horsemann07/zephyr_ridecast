package com.ridecast.gpssender.ui.screens

import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.ui.*
import com.ridecast.gpssender.ui.components.*

@Composable fun HomeScreen(state: RideState, settings: Settings, start: () -> Unit, stop: () -> Unit, connect: () -> Unit) {
    Tile { Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) { Section("RideCast device"); Status(if(state.healthy) "STREAMING" else if(state.running) "WAITING" else "IDLE",if(state.healthy) Green else if(state.running) Amber else Muted) }; Detail("ESP endpoint","${settings.host}:${settings.port}"); Detail("Wi-Fi / TCP","${state.wifi} / ${state.tcp}") }
    Tile { Speedometer(state.fix?.speedMps?.times(3.6),state.fresh); Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) { Label("GPS course"); Text(if(state.fresh) fmt(state.fix?.bearing,0)+"°" else "—") }; Detail("Accuracy",if(state.fresh) fmt(state.fix?.accuracyM)+" m" else "—") }
    Tile { Section("Live location"); Detail("Latitude",if(state.fresh) fmt(state.fix?.latitude,7) else "—"); Detail("Longitude",if(state.fresh) fmt(state.fix?.longitude,7) else "—"); Detail("Fix age",if(state.fix!=null) "${state.fixAgeMs} ms" else "—",if(state.fresh) Green else Amber) }
    Row(horizontalArrangement=Arrangement.spacedBy(8.dp)) { Metric("TX",state.sent.toString(),Modifier.weight(1f)); Metric("ACK",state.ack.toString(),Modifier.weight(1f),Green); Metric("Failed",state.failed.toString(),Modifier.weight(1f),Red) }
    state.error?.let { Text(it,color=Amber) }
    if(state.running) OutlinedButton(stop,Modifier.fillMaxWidth().height(54.dp),colors=ButtonDefaults.outlinedButtonColors(contentColor=Red)) { Text("■  Stop streaming") }
    else Button(start,Modifier.fillMaxWidth().height(54.dp)) { Text("▶  Start RideCast") }
    TextButton(connect,Modifier.fillMaxWidth()) { Text("Connection details") }
    Label("Start or stop only while safely stationary.")
}
