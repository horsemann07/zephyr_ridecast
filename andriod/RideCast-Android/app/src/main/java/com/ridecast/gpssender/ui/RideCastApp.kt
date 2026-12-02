package com.ridecast.gpssender.ui

import androidx.compose.foundation.Image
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

@OptIn(ExperimentalMaterial3Api::class)
@Composable fun RideCastApp(state: RideState, settings: Settings, start:()->Unit, stop:()->Unit, wifi:()->Unit, save:(Settings)->Unit, clear:()->Unit, share:()->Unit) {
    var tab by rememberSaveable { mutableIntStateOf(0) }
    val names=listOf("Home","Connect","Activity","Settings")
    val icons=listOf(Icons.Outlined.Home,Icons.Outlined.Wifi,Icons.Outlined.ShowChart,Icons.Outlined.Settings)
    Scaffold(topBar={ TopAppBar(title={ Row(verticalAlignment=Alignment.CenterVertically,horizontalArrangement=Arrangement.spacedBy(9.dp)) { Image(painterResource(R.drawable.ic_ridecast),null,Modifier.size(34.dp)); Text(if(tab==0) "RideCast" else names[tab],fontWeight=FontWeight.Bold) } },colors=TopAppBarDefaults.topAppBarColors(containerColor=Night)) },bottomBar={ NavigationBar(containerColor=Panel) { names.forEachIndexed { i,name -> NavigationBarItem(selected=tab==i,onClick={tab=i},icon={Icon(icons[i],contentDescription=name)},label={Text(name)},colors=NavigationBarItemDefaults.colors(selectedIconColor=Cyan,selectedTextColor=Cyan,indicatorColor=Outline,unselectedIconColor=Muted,unselectedTextColor=Muted)) } } }) { padding ->
        key(tab) { Column(Modifier.fillMaxSize().padding(padding).verticalScroll(rememberScrollState()).padding(horizontal=16.dp,vertical=10.dp),verticalArrangement=Arrangement.spacedBy(12.dp)) {
            when(tab) { 0->HomeScreen(state,settings,start,stop,{tab=1}); 1->ConnectionScreen(state,settings,wifi,start,stop); 2->ActivityScreen(state,clear,share); 3->SettingsScreen(settings,state.running,save,share) }
            Spacer(Modifier.height(12.dp))
        } }
    }
}
@Preview(showBackground=true, widthDp=390, heightDp=850)
@Composable fun DashboardPreview() { RideCastTheme { RideCastApp(RideState(running=true,wifi=Link.CONNECTED,tcp=Link.CONNECTED,localIp="192.168.4.2",fix=Fix(28.6139,77.209,42/3.6,246.0,3.0,0),fixAgeMs=500,sent=124,ack=124,lastAckAt=1,rttMs=12),Settings(),{},{},{},{},{},{}) } }
