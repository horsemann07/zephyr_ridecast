package com.ridecast.gpssender.infotainment

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.provider.ContactsContract
import android.provider.Settings
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import androidx.core.app.NotificationManagerCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import android.media.session.PlaybackState
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.graphics.Color
import androidx.compose.runtime.saveable.rememberSaveable
import com.ridecast.gpssender.model.RideState
import com.ridecast.gpssender.model.Link
import com.ridecast.gpssender.network.LocalVehicleWifi
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive

@Composable private fun Group(title:String, content:@Composable ColumnScope.()->Unit){Card(Modifier.fillMaxWidth()){Column(Modifier.padding(12.dp),verticalArrangement=Arrangement.spacedBy(8.dp)){Text(title,style=MaterialTheme.typography.titleMedium);content()}}}
@Composable fun PhoneScreen(tab:String, running:Boolean, ride:RideState?=null, start:()->Unit={}, stop:()->Unit={}){
    val ctx=LocalContext.current;PhoneHub.init(ctx)
    val favorites by PhoneHub.favorites.collectAsStateWithLifecycle();val ble by PhoneHub.ble.state.collectAsStateWithLifecycle();val devices by PhoneHub.ble.devices.collectAsStateWithLifecycle()
    val media by PhoneHub.media.collectAsStateWithLifecycle();val actions by PhoneHub.mediaActions.collectAsStateWithLifecycle();val playing by PhoneHub.mediaPlaying.collectAsStateWithLifecycle();val audio by PhoneHub.audioDevice.collectAsStateWithLifecycle();val position by PhoneHub.mediaPosition.collectAsStateWithLifecycle();val duration by PhoneHub.mediaDuration.collectAsStateWithLifecycle()
    val alerts by PhoneHub.alerts.collectAsStateWithLifecycle();val forwarding by PhoneHub.forwarding.collectAsStateWithLifecycle();val sources by PhoneHub.sources.collectAsStateWithLifecycle();val status by PhoneHub.status.collectAsStateWithLifecycle();val display by PhoneHub.display.collectAsStateWithLifecycle();val replies by PhoneHub.replies.collectAsStateWithLifecycle()
    val listenerConnected by PhoneHub.listenerConnected.collectAsStateWithLifecycle();val notificationStatus by PhoneHub.notificationStatus.collectAsStateWithLifecycle()
    var feedback by remember{mutableStateOf("")};var refreshed by remember{mutableIntStateOf(0)}
    val owner=LocalLifecycleOwner.current
    DisposableEffect(owner){val observer=LifecycleEventObserver{_,event->if(event==Lifecycle.Event.ON_RESUME)refreshed++};owner.lifecycle.addObserver(observer);onDispose{owner.lifecycle.removeObserver(observer)}}
    fun has(p:String)=ContextCompat.checkSelfPermission(ctx,p)==PackageManager.PERMISSION_GRANTED
    val nearby=if(Build.VERSION.SDK_INT>=31)arrayOf(Manifest.permission.BLUETOOTH_SCAN,Manifest.permission.BLUETOOTH_CONNECT) else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
    val callPerms=arrayOf(Manifest.permission.READ_PHONE_STATE,Manifest.permission.ANSWER_PHONE_CALLS,Manifest.permission.CALL_PHONE)
    val access=remember(refreshed){ctx.packageName in NotificationManagerCompat.getEnabledListenerPackages(ctx)}
    val btOk=remember(refreshed){nearby.all(::has)};val callsOk=remember(refreshed){callPerms.all(::has)}
    val permissions=rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()){refreshed++;feedback="Permissions updated"}
    val localWifiPerms=if(Build.VERSION.SDK_INT>=33)arrayOf(Manifest.permission.NEARBY_WIFI_DEVICES,Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION) else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION)
    val localWifiOk=remember(refreshed){localWifiPerms.all(::has)}
    val picker=rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()){r->r.data?.data?.let{uri->runCatching{ctx.contentResolver.query(uri,arrayOf(ContactsContract.CommonDataKinds.Phone.DISPLAY_NAME,ContactsContract.CommonDataKinds.Phone.NUMBER),null,null,null)?.use{c->if(c.moveToFirst())PhoneHub.add(c.getString(0).orEmpty(),c.getString(1).orEmpty())}}.onFailure{feedback="Contact unavailable"}}}
    when(tab){
        "Home"->{
            val localStatus by LocalVehicleWifi.status.collectAsStateWithLifecycle()
            val savedSsid by LocalVehicleWifi.savedSsid.collectAsStateWithLifecycle()
            val wifiStorageStatus by LocalVehicleWifi.storageStatus.collectAsStateWithLifecycle()
            val scanning by PhoneHub.ble.scanActive.collectAsStateWithLifecycle();val names by PhoneHub.ble.deviceNames.collectAsStateWithLifecycle()
            var wifiExpanded by rememberSaveable{mutableStateOf(false)};var bleExpanded by rememberSaveable{mutableStateOf(false)};var permissionExpanded by rememberSaveable{mutableStateOf(false)}
            var password by remember{mutableStateOf("")};var reveal by remember{mutableStateOf(false)};var ssid by rememberSaveable{mutableStateOf(savedSsid ?: "Ridcast")}; LaunchedEffect(savedSsid){ if(savedSsid != null && password.isEmpty()) ssid = savedSsid!! };var networks by remember{mutableStateOf<List<String>>(emptyList())};var scanningWifi by remember{mutableStateOf(false)}
            val wifiManager=remember{ctx.applicationContext.getSystemService(android.net.wifi.WifiManager::class.java)}
            fun readNetworks(){networks=runCatching{wifiManager.scanResults.map{it.SSID}.filter{it.isNotBlank()}.distinct().sorted()}.getOrDefault(emptyList())}
            DisposableEffect(wifiExpanded){if(!wifiExpanded)onDispose{} else {val receiver=object:android.content.BroadcastReceiver(){override fun onReceive(c:android.content.Context,i:Intent){readNetworks();scanningWifi=false}};ContextCompat.registerReceiver(ctx,receiver,android.content.IntentFilter(android.net.wifi.WifiManager.SCAN_RESULTS_AVAILABLE_ACTION),ContextCompat.RECEIVER_EXPORTED);readNetworks();onDispose{runCatching{ctx.unregisterReceiver(receiver)}}}}
            LaunchedEffect(scanningWifi){if(scanningWifi){delay(12000);readNetworks();scanningWifi=false}}
            val wifiOk=localStatus=="Local Wi-Fi connected"||ride?.wifi==Link.CONNECTED
            val connecting=localStatus.startsWith("Waiting")
            LaunchedEffect(localStatus){if(localStatus=="Local Wi-Fi connected"){password="";reveal=false;wifiExpanded=false}}
            LaunchedEffect(ble){if(ble=="Connected")bleExpanded=false}
            val green=Color(0xFF16804A)
            Group("RideCast connection"){
                TextButton({wifiExpanded=!wifiExpanded},Modifier.fillMaxWidth()){Text("1. Local Wi-Fi",Modifier.weight(1f));Text(if(wifiOk)"✓ Connected" else if(connecting)"Connecting…" else "Connect",color=if(wifiOk)green else MaterialTheme.colorScheme.primary);Text(if(wifiExpanded)" ▲" else " ▼")}
                if(wifiExpanded){
                    if(!localWifiOk)OutlinedButton({permissions.launch(localWifiPerms)}){Text("Allow Wi-Fi and location")}
                    if(wifiOk){Text(localStatus);OutlinedButton({val managed=LocalVehicleWifi.network!=null;LocalVehicleWifi.disconnect(ctx);if(!managed)ctx.startActivity(Intent(Settings.ACTION_WIFI_SETTINGS))}){Text("Disconnect")}}
                    else if(connecting){LinearProgressIndicator(Modifier.fillMaxWidth());TextButton({LocalVehicleWifi.disconnect(ctx)}){Text("Cancel")}}
                    else {
                        if(savedSsid != null) {
                            Text("Saved network: ${savedSsid}",style=MaterialTheme.typography.bodySmall)
                            Button({LocalVehicleWifi.connectSaved(ctx)},enabled=localWifiOk,modifier=Modifier.fillMaxWidth()){Text("Connect saved Wi-Fi")}
                        }
                        OutlinedButton({scanningWifi=runCatching{wifiManager.startScan()}.getOrDefault(false);readNetworks();if(!scanningWifi)feedback="Showing cached Wi-Fi scan results"},enabled=localWifiOk){Text("Scan Wi-Fi")};if(scanningWifi)LinearProgressIndicator(Modifier.fillMaxWidth());networks.forEach{n->Row{RadioButton(ssid==n,{if(ssid!=n){ssid=n;password=""}});Text(n,Modifier.padding(top=12.dp))}};OutlinedTextField(ssid,{if(ssid!=it){ssid=it;password=""}},label={Text("Network name")},singleLine=true,modifier=Modifier.fillMaxWidth());OutlinedTextField(password,{password=it},label={Text("Password")},singleLine=true,visualTransformation=if(reveal)VisualTransformation.None else PasswordVisualTransformation(),modifier=Modifier.fillMaxWidth());Row{Checkbox(reveal,{reveal=it});Text("Show password",Modifier.padding(top=12.dp))};Button({LocalVehicleWifi.connect(ctx,ssid,password);reveal=false},enabled=localWifiOk&&ssid.isNotBlank()&&password.length in 8..63){Text("Connect")};Text(localStatus)}
                    if(savedSsid != null || wifiStorageStatus.isNotEmpty()) {
                        TextButton({LocalVehicleWifi.forget(ctx);password="";reveal=false;ssid="Ridcast"}){Text("Forget saved Wi-Fi")}
                    }
                    if(wifiStorageStatus.isNotEmpty()) Text(wifiStorageStatus,style=MaterialTheme.typography.bodySmall)
                    Text(LocalVehicleWifi.internetStatus(ctx),style=MaterialTheme.typography.bodySmall)
                }
                HorizontalDivider()
                TextButton({bleExpanded=!bleExpanded},Modifier.fillMaxWidth()){Text("2. RideCast Bluetooth",Modifier.weight(1f));Text(if(ble=="Connected")"✓ Connected" else if(ble.startsWith("Connecting"))"Connecting…" else "Connect",color=if(ble=="Connected")green else MaterialTheme.colorScheme.primary);Text(if(bleExpanded)" ▲" else " ▼")}
                if(bleExpanded){Text(ble);if(!btOk)OutlinedButton({permissions.launch(nearby)}){Text("Allow Bluetooth")};if(ble=="Connected"||ble.startsWith("Connecting")){if(ble!="Connected")LinearProgressIndicator(Modifier.fillMaxWidth());OutlinedButton({PhoneHub.disconnect()}){Text("Disconnect")}}else {Button({PhoneHub.ble.scan()},enabled=btOk&&!scanning){Text("Scan Bluetooth")};if(scanning)LinearProgressIndicator(Modifier.fillMaxWidth());devices.forEach{d->OutlinedButton({PhoneHub.connect(d)},enabled=btOk){Text("${names[d]?:"RideCast"} · $d")}}};TextButton({PhoneHub.forget();ctx.startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS))},enabled=btOk){Text("Forget device / Android unpair")};Text("Enter the PIN shown on H7 if requested.",style=MaterialTheme.typography.bodySmall)}
                HorizontalDivider()
                TextButton({permissionExpanded=!permissionExpanded},Modifier.fillMaxWidth()){Text("3. Permissions",Modifier.weight(1f));Text(if(btOk&&callsOk&&access&&localWifiOk)"✓ Granted" else "Review");Text(if(permissionExpanded)" ▲" else " ▼")}
                if(permissionExpanded){if(!btOk)OutlinedButton({permissions.launch(nearby)}){Text("Allow Bluetooth")};if(!localWifiOk)OutlinedButton({permissions.launch(localWifiPerms)}){Text("Allow Wi-Fi / GPS")};if(!callsOk)OutlinedButton({permissions.launch(callPerms)}){Text("Allow phone controls")};if(!has(Manifest.permission.READ_CONTACTS)||!has(Manifest.permission.READ_CALL_LOG))OutlinedButton({permissions.launch(arrayOf(Manifest.permission.READ_CONTACTS,Manifest.permission.READ_CALL_LOG))}){Text("Allow caller identification")};if(!access)OutlinedButton({ctx.startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))}){Text("Notification access")}}
                HorizontalDivider();Button(if(running)stop else start,Modifier.fillMaxWidth()){Text(if(running)"Stop RideCast" else "4. Start RideCast")}
                Text(when{running&&ride?.healthy==true&&ble=="Connected"->"✓ RideCast ready";running->"RideCast running · ${if(ble=="Connected")"BLE ready" else "BLE not connected"}";else->"RideCast stopped"},color=if(running&&ride?.healthy==true&&ble=="Connected")green else MaterialTheme.colorScheme.onSurface)
            }
        }

        "Calls"->{Group("Favorite contacts (${favorites.size}/10)"){
            Text("Choose contacts here. Dial, accept and reject calls from the RideCast display. Your normal phone app stays default.")
            Button({picker.launch(Intent(Intent.ACTION_PICK,ContactsContract.CommonDataKinds.Phone.CONTENT_URI))},enabled=favorites.size<10){Text("Add phone contact")}
            if(!callsOk)Text("Enable phone permissions in Setup before using H7 call controls.")
            Text(if(ble=="Connected")status else "Favorites saved on phone; waiting for BLE")
            favorites.forEachIndexed{i,f->OutlinedCard(Modifier.fillMaxWidth()){Column(Modifier.padding(8.dp)){Text(f.name,style=MaterialTheme.typography.titleMedium);Text(f.number);Row{TextButton({PhoneHub.move(i,-1)},enabled=i>0){Text("Up")};TextButton({PhoneHub.move(i,1)},enabled=i<favorites.lastIndex){Text("Down")};TextButton({PhoneHub.remove(i)}){Text("Remove")}}}}}
            OutlinedButton({PhoneHub.sync()},enabled=ble=="Connected"){Text("Sync now")}
        }}
        "Music"->{Group("Now playing"){
            Text(media);if(!access)Text("Grant notification and media access in Setup.") else if(!running)Text("Start RideCast to monitor the media session.") else if(actions==0L)Text("Open a music app and start playback.")
            if(duration>0){LinearProgressIndicator(progress={ (position.toFloat()/duration).coerceIn(0f,1f) },modifier=Modifier.fillMaxWidth());Text("${position/1000}s / ${duration/1000}s")}
            fun submit(code:Int){feedback=if(PhoneHub.mediaAction(code))"Command submitted" else "Not supported by active player"}
            Row(horizontalArrangement=Arrangement.spacedBy(4.dp)){OutlinedButton({submit(100)},enabled=access&&running&&(actions and PlaybackState.ACTION_SKIP_TO_PREVIOUS!=0L)){Text("Previous")};Button({submit(99)},enabled=access&&running&&(actions and (if(playing)514L else 516L)!=0L)){Text(if(playing)"Pause" else "Play")};OutlinedButton({submit(101)},enabled=access&&running&&(actions and PlaybackState.ACTION_SKIP_TO_NEXT!=0L)){Text("Next")}}
            Row{TextButton({submit(102)},enabled=access&&running&&(actions and (PlaybackState.ACTION_SEEK_TO or PlaybackState.ACTION_REWIND)!=0L)){Text(if(actions and PlaybackState.ACTION_SEEK_TO!=0L)"−10 sec" else "Rewind")};TextButton({submit(103)},enabled=access&&running&&(actions and (PlaybackState.ACTION_SEEK_TO or PlaybackState.ACTION_FAST_FORWARD)!=0L)){Text(if(actions and PlaybackState.ACTION_SEEK_TO!=0L)"+10 sec" else "Forward")}}
        };Group("Bluetooth audio device"){Text(audio);var details by rememberSaveable{mutableStateOf(false)};TextButton({details=!details}){Text(if(details)"Hide details" else "Audio details")};if(details)Text("Audio is routed directly by Android to connected earbuds or headset.")}}
        "Alerts"->{Group("Forward notifications"){
            Text(if(access)"Notification access granted" else "Grant notification access in Setup")
            Text(if(listenerConnected)"Notification listener connected" else "Notification listener not connected; check Setup permission")
            Text(when{!running->"Start RideCast to forward new messages";ble!="Connected"->"Waiting for BLE connection";!forwarding->"Forward previews is OFF (separate from popup setting)";else->"New notifications from selected apps will be forwarded"})
            Row{Text("Forward previews",Modifier.weight(1f));Switch(forwarding,PhoneHub::setForward,enabled=access)}
            var appsExpanded by rememberSaveable{mutableStateOf(false)};var search by remember{mutableStateOf("")};val observed by PhoneHub.observedSources.collectAsStateWithLifecycle()
            TextButton({appsExpanded=!appsExpanded}){Text("Select applications (${sources.size}) ${if(appsExpanded)"▲" else "▼"}")}
            if(appsExpanded){OutlinedTextField(search,{search=it},label={Text("Search apps")},singleLine=true);val available=remember(observed,refreshed){PhoneHub.installedSources()};available.filter{it.value.contains(search,true)}.toList().sortedBy{it.second.lowercase()}.forEach{(key,label)->Row{Checkbox(key in sources,{PhoneHub.setSource(key,it)},enabled=access);Text(label,Modifier.padding(top=12.dp))}}}
            Text(notificationStatus)
        };Group("Quick replies"){Text("Three presets for notification replies and rejecting a call with SMS. Sent only when selected on H7.");replies.forEachIndexed{i,t->var draft by remember(t){mutableStateOf(t)};OutlinedTextField(draft,{draft=it.take(32)},label={Text("Reply ${i+1}")},singleLine=true,modifier=Modifier.fillMaxWidth());TextButton({PhoneHub.setReply(i,draft)},enabled=draft.isNotBlank()&&draft!=t){Text("Save reply ${i+1}")}}};Group("Recent alerts"){if(alerts.isEmpty())Text("No forwarded alerts");alerts.forEach{Text(it)};TextButton({PhoneHub.alerts.value=emptyList();PhoneHub.clearReply()},enabled=alerts.isNotEmpty()){Text("Clear history")}}}
        "Settings"->{Group("1 · Permissions"){
            Text("Nearby devices: ${if(btOk)"Granted" else "Required"}");if(!btOk)OutlinedButton({permissions.launch(nearby)}){Text("Allow Bluetooth")}
            Text("Phone: ${if(callsOk)"Granted" else "Required"}");if(!callsOk)OutlinedButton({permissions.launch(callPerms)}){Text("Allow phone controls")}
            Text("Notification and media: ${if(access)"Granted" else "Required"}");if(!access)OutlinedButton({ctx.startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))}){Text("Grant access")}
            Text("Native dialer retained; some phone models restrict remote call actions.")
        if(!has(Manifest.permission.READ_CONTACTS)||!has(Manifest.permission.READ_CALL_LOG))OutlinedButton({permissions.launch(arrayOf(Manifest.permission.READ_CONTACTS,Manifest.permission.READ_CALL_LOG))}){Text("Allow caller identification")}
            if(!has(Manifest.permission.SEND_SMS))OutlinedButton({permissions.launch(arrayOf(Manifest.permission.SEND_SMS))}){Text("Allow reject-with-SMS (optional)")}
        };Group("H7 display preferences"){
            val auto by PhoneHub.autoBle.collectAsStateWithLifecycle();Row{Text("Auto reconnect Bluetooth",Modifier.weight(1f));Switch(auto,PhoneHub::setAutoBle)}
            listOf("Calls + Alerts","Calls only","Alerts only","Do Not Disturb").forEachIndexed{i,n->Row{RadioButton(display.policy==i,{PhoneHub.settings(display.copy(policy=i))});Text(n,Modifier.padding(top=12.dp))}}
            Row{Text("Popups",Modifier.weight(1f));Switch(display.popups,{PhoneHub.settings(display.copy(popups=it))})};Row{Text("Dark display",Modifier.weight(1f));Switch(display.dark,{PhoneHub.settings(display.copy(dark=it))})};Row{Text("Debug display",Modifier.weight(1f));Switch(display.debug,{PhoneHub.settings(display.copy(debug=it))})}
        }}
    }
    if(feedback.isNotBlank())Text(feedback)
}
