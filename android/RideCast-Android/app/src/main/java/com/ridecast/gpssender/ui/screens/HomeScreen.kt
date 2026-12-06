package com.ridecast.gpssender.ui.screens

import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.ui.*
import com.ridecast.gpssender.ui.components.*

@Composable fun HomeScreen(state: RideState, settings: Settings, start: () -> Unit, stop: () -> Unit, connect: () -> Unit) {
    Tile { Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween,verticalAlignment=androidx.compose.ui.Alignment.CenterVertically){Section("Live speed");Text(if(state.fresh) fmt(state.fix?.speedMps?.times(3.6),0)+" km/h" else "— km/h",style=MaterialTheme.typography.headlineSmall)} }
    com.ridecast.gpssender.infotainment.PhoneScreen("Home",state.running,state,start,stop)
    state.error?.let { Text(it,color=Amber) }
}
@Composable fun GpsDiagnostics(state:RideState,settings:Settings){
    var expanded by rememberSaveable{mutableStateOf(false)}
    Tile { TextButton({expanded=!expanded},Modifier.fillMaxWidth()){Text(if(expanded) "Hide GPS and diagnostics ▲" else "GPS and diagnostics ▼")}
        if(expanded){ Detail("ESP endpoint","${settings.host}:${settings.port}"); Detail("GPS course",if(state.fresh) fmt(state.fix?.bearing,0)+"°" else "—"); Detail("Accuracy",if(state.fresh) fmt(state.fix?.accuracyM)+" m" else "—"); Detail("Latitude",if(state.fresh) fmt(state.fix?.latitude,7) else "—"); Detail("Longitude",if(state.fresh) fmt(state.fix?.longitude,7) else "—"); Detail("TX / ACK / Failed","${state.sent} / ${state.ack} / ${state.failed}") }
    }
}
