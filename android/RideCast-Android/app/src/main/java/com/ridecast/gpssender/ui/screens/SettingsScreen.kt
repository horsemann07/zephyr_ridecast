package com.ridecast.gpssender.ui.screens

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import com.ridecast.gpssender.model.Settings
import com.ridecast.gpssender.ui.*
import com.ridecast.gpssender.ui.components.*

@Composable fun SettingsScreen(settings: Settings, running: Boolean, save: (Settings)->Unit, share: ()->Unit, debug: Boolean = true) {
    var host by remember(settings) { mutableStateOf(settings.host) }; var port by remember(settings) { mutableStateOf(settings.port.toString()) }; var interval by remember(settings) { mutableStateOf(settings.intervalMs.toString()) }; var retry by remember(settings) { mutableStateOf(settings.autoReconnect) }; var background by remember(settings) { mutableStateOf(settings.keepBackground) }
    val draft=Settings(host.trim(),port.toIntOrNull() ?: 0,interval.toLongOrNull() ?: 0,retry,background)
    if(debug) Tile { Section("Device"); OutlinedTextField(host,{host=it},Modifier.fillMaxWidth(),enabled=!running,label={Text("ESP IPv4 address")},singleLine=true,keyboardOptions=KeyboardOptions(keyboardType=KeyboardType.Decimal)); OutlinedTextField(port,{port=it},Modifier.fillMaxWidth(),enabled=!running,label={Text("TCP port")},singleLine=true,keyboardOptions=KeyboardOptions(keyboardType=KeyboardType.Number)); Label("Defaults: 192.168.4.1 · 4242") }
    Tile { Section("Streaming"); if(debug) OutlinedTextField(interval,{interval=it},Modifier.fillMaxWidth(),enabled=!running,label={Text("GPS interval (500–2000 ms)")},singleLine=true,keyboardOptions=KeyboardOptions(keyboardType=KeyboardType.Number)); Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) { Text("Auto reconnect",Modifier.weight(1f)); Switch(retry,{retry=it},enabled=!running) }; Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) { Text("Background streaming",Modifier.weight(1f)); Switch(background,{background=it},enabled=!running) }; Label("Settings apply to the next session. Background streaming uses a location foreground service.") }
    Button({save(draft)},Modifier.fillMaxWidth(),enabled=!running && draft.valid() && draft!=settings) { Text("Save settings") }; if(running) Label("Stop the current session before editing settings.") else if(!draft.valid()) Text("Enter a valid IPv4 address, port and update interval.",color=Amber)
    Tile { Section("Application"); Detail("Appearance","Navyantra Tech"); Detail("Version","2.0.0-dev.3"); if(debug) OutlinedButton(share,Modifier.fillMaxWidth()) { Text("Share diagnostic logs") }; Label("Location is sent unencrypted to the configured local ESP endpoint. Search and routing use openrouteservice by HeiGIT. Street maps use OpenStreetMap. Internet requests use your internet connection.") }
}
