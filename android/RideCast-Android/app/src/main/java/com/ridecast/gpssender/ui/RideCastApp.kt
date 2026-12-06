package com.ridecast.gpssender.ui

import androidx.compose.foundation.Image
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.tooling.preview.Preview
import com.ridecast.gpssender.R
import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.ui.screens.*
import com.ridecast.gpssender.navigation.v13.NavSession
import com.ridecast.gpssender.navigation.v13.NavigationV13Screen

@OptIn(ExperimentalMaterial3Api::class)
@Composable fun RideCastApp(state: RideState, settings: Settings, start:()->Unit, stop:()->Unit, wifi:()->Unit, save:(Settings)->Unit, clear:()->Unit, share:()->Unit) {
    // Save stable tab names instead of positional IDs, so Map can be reordered.
    val stopAll: ()->Unit = {NavSession.stop();stop()}
    LaunchedEffect(state.running){if(!state.running) NavSession.stopIfRunning()}
    var tab by rememberSaveable { mutableStateOf("Home") }
    var debug by rememberSaveable { mutableStateOf(false) }
    val callRequest by com.ridecast.gpssender.infotainment.PhoneHub.dialRequest.collectAsState()
    LaunchedEffect(callRequest){if(callRequest!=null)tab="Calls"}
    LaunchedEffect(debug,tab) { if(!debug && tab=="Usage") tab="Map" }
    val names = listOf("Home", "Map", "Calls", "Music", "Alerts", "Settings")
    val icons = listOf(Icons.Outlined.Home, Icons.Outlined.Map, Icons.Outlined.Call, Icons.Outlined.MusicNote, Icons.Outlined.Notifications, Icons.Outlined.Settings)
    Scaffold(
        containerColor=Cream,
        topBar={
            TopAppBar(
                title={ Row(verticalAlignment=Alignment.CenterVertically, horizontalArrangement=Arrangement.spacedBy(10.dp)) {
                    Image(painterResource(R.drawable.ic_ridecast), "Navyantra Tech", Modifier.size(40.dp).clip(RoundedCornerShape(8.dp)))
                    Column {
                        Text(if(tab=="Home") "RideCast" else tab, fontWeight=FontWeight.Bold)
                        Text("Navyantra Tech", color=Yellow, style=MaterialTheme.typography.labelSmall)
                    }
                } },
                actions={},
                colors=TopAppBarDefaults.topAppBarColors(containerColor=Navy, titleContentColor=androidx.compose.ui.graphics.Color.White)
            )
        },
        bottomBar={
            NavigationBar(containerColor=Navy) {
                names.forEachIndexed { i, name ->
                    NavigationBarItem(
                        selected=tab==name, onClick={tab=name},
                        icon={ Icon(icons[i], contentDescription=name, modifier=Modifier.size(if(name=="Map") 26.dp else 24.dp)) },
                        label={ Text(if(name=="Settings") "Setup" else name, maxLines=1, style=MaterialTheme.typography.labelSmall) },
                        colors=NavigationBarItemDefaults.colors(
                            selectedIconColor=Navy, selectedTextColor=Yellow,
                            indicatorColor=Yellow, unselectedIconColor=NavMuted,
                            unselectedTextColor=NavMuted)
                    )
                }
            }
        }
    ) { padding ->
        key(tab) {
            Column(Modifier.fillMaxSize().padding(padding).verticalScroll(rememberScrollState()).padding(horizontal=16.dp,vertical=10.dp),verticalArrangement=Arrangement.spacedBy(12.dp)) {
                when(tab) {
                    "Home" -> HomeScreen(state,settings,start,stopAll,{tab="Settings"})
                    "Calls", "Music", "Alerts" -> com.ridecast.gpssender.infotainment.PhoneScreen(tab,state.running)
                    "Connect" -> if(debug) {
                        ConnectionScreen(state,settings,wifi,start,stopAll)
                        HorizontalDivider()
                        ActivityScreen(state,clear,share)
                    } else {
                        Text("Connect to RideCast",style=MaterialTheme.typography.headlineSmall)
                        Text(if(state.tcp==Link.CONNECTED) "Display connected" else "Connect your phone to RideCast Wi-Fi")
                        OutlinedButton(wifi,Modifier.fillMaxWidth()){Text("Wi-Fi settings")}
                        if(state.running) OutlinedButton(stopAll,Modifier.fillMaxWidth()){Text("Disconnect")} else Button(start,Modifier.fillMaxWidth()){Text("Connect")}
                    }
                    "Map" -> NavigationV13Screen(state,settings,start,debug)
                    "Usage" -> com.ridecast.gpssender.navigation.v13.DemoUsageScreen()
                    "Settings" -> { com.ridecast.gpssender.infotainment.PhoneScreen(tab,state.running); TextButton({debug=!debug}){Text(if(debug) "Debug mode" else "User mode")}; SettingsScreen(settings,state.running,save,share,debug); GpsDiagnostics(state,settings); Text("RideCast v2.0.0",style=MaterialTheme.typography.labelMedium); if(debug){ ConnectionScreen(state,settings,wifi,start,stopAll); ActivityScreen(state,clear,share); com.ridecast.gpssender.navigation.v13.DemoUsageScreen() } }
                    else -> HomeScreen(state,settings,start,stopAll,{tab="Connect"})
                }
                Spacer(Modifier.height(12.dp))
            }
        }
    }
}
@Preview(showBackground=true, widthDp=390, heightDp=850)
@Composable fun DashboardPreview() { RideCastTheme { RideCastApp(RideState(running=true,wifi=Link.CONNECTED,tcp=Link.CONNECTED,localIp="192.168.4.2",fix=Fix(28.6139,77.209,42/3.6,246.0,3.0,0),fixAgeMs=500,sent=124,ack=124,lastAckAt=1,rttMs=12),Settings(),{},{},{},{},{},{}) } }
