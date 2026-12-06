package com.ridecast.gpssender.navigation.v13
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import android.graphics.BitmapFactory
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.ridecast.gpssender.model.*
import kotlinx.coroutines.*
import java.util.Locale

@Composable fun NavigationV13Screen(state:RideState,settings:Settings,startGps:()->Unit,debug:Boolean) {
    val context=LocalContext.current.applicationContext;val scope=rememberCoroutineScope();val nav by NavSession.state.collectAsState()
    var query by rememberSaveable{mutableStateOf("")};var results by remember{mutableStateOf(emptyList<Destination>())};var searchMessage by remember{mutableStateOf("")};var searching by remember{mutableStateOf(false)}
    val quota by DemoQuota.status.collectAsState()
    LaunchedEffect(context){while(isActive){DemoQuota.refresh(context);delay(1000)}}
    val gpsReady=state.fresh && (state.fix?.accuracyM ?: Double.POSITIVE_INFINITY)<=100.0
    val ready=state.running&&gpsReady&&state.tcp==Link.CONNECTED
    val searchingAllowed=nav.route==null&&!nav.busy&&!nav.mapInFlight&&!quota.blocked
    Text(if(nav.route==null)"Where to?" else "Navigation",style=MaterialTheme.typography.headlineSmall)
    Text(when{!state.running->"Start RideCast to stream location";state.wifi!=Link.CONNECTED->"Waiting for RideCast Wi-Fi";state.tcp!=Link.CONNECTED->"Wi-Fi connected · waiting for vehicle TCP";!gpsReady->"Vehicle TCP connected · waiting for fresh, accurate phone GPS";else->"Vehicle connected · GPS ready"},style=MaterialTheme.typography.bodySmall)
    if(!state.running&&state.error!=null)Text(state.error,color=MaterialTheme.colorScheme.error)
    if(!state.running)Button(onClick=startGps,modifier=Modifier.fillMaxWidth()){Text("Connect vehicle")}
    if(searchingAllowed){
        OutlinedTextField(query,{query=it;results=emptyList();searchMessage=""},enabled=!searching,label={Text("Destination or latitude, longitude")},singleLine=true,modifier=Modifier.fillMaxWidth())
        Button(onClick={searching=true;val text=query.trim();results=emptyList();searchMessage="";scope.launch{
            try{results=RouteProvider.search(context,text);searchMessage=if(results.isEmpty())"No destinations found" else ""}
            catch(e:CancellationException){throw e}catch(e:Exception){searchMessage=e.message?:"Search failed"}finally{searching=false}
        }},modifier=Modifier.fillMaxWidth(),enabled=query.isNotBlank()&&!searching&&!quota.blocked){Text(if(searching)"Searching…" else "Search")}
        if(results.isNotEmpty()&&!ready)Text(when{!state.running->"Start RideCast before selecting a route.";state.tcp!=Link.CONNECTED->"Search completed. Waiting for vehicle TCP connection.";else->"Search completed. Waiting for a GPS fix (age ≤ 3 seconds, accuracy ≤ 100 m)."},style=MaterialTheme.typography.bodySmall)
        results.forEach{d->OutlinedButton(onClick={results=emptyList();searchMessage="";NavSession.prepare(context,settings.host,d)},modifier=Modifier.fillMaxWidth(),enabled=ready&&!searching&&!nav.busy&&!quota.blocked){Text(d.name)}}
    }
    nav.destination?.let{Text(it.name,style=MaterialTheme.typography.titleMedium)}
    val jpg=nav.jpeg;val view=nav.viewport
    if(jpg!=null&&view!=null){
        val bitmap=remember(jpg){BitmapFactory.decodeByteArray(jpg,0,jpg.size)}
        if(bitmap!=null)Box(Modifier.fillMaxWidth().aspectRatio(480f/272f)) {
            Image(bitmap.asImageBitmap(),"OpenStreetMap route",Modifier.fillMaxSize())
            Canvas(Modifier.fillMaxSize()){
                state.fix?.takeIf{state.fresh}?.let{f->val pt=Point(f.latitude,f.longitude);val x=view.x(pt)/480*size.width;val y=view.y(pt)/272*size.height
                    if(x in 0f..size.width&&y in 0f..size.height){drawCircle(Color.White,8f,Offset(x,y));drawCircle(Color(0xffdc2626),5f,Offset(x,y))}}
            }
        }
    }
    if(nav.guidance.state in 1..2){Text(String.format(Locale.US,"%.1f km · %d min",nav.guidance.remaining/1000.0,(nav.guidance.seconds+59)/60),style=MaterialTheme.typography.titleLarge)}
    if(nav.guidance.state==2){val turn=listOf("Follow route","Straight","Left","Right","U-turn","Roundabout","Keep left","Keep right","Arrive","Merge","Exit").getOrElse(nav.guidance.turn){"Follow route"};Text("$turn in ${nav.guidance.next} m",style=MaterialTheme.typography.titleMedium);if(nav.guidance.road.isNotBlank()&&nav.guidance.road!="-")Text(nav.guidance.road)}
    if(nav.guidance.state==1)Button(onClick={NavSession.start()},modifier=Modifier.fillMaxWidth(),enabled=ready&&!quota.blocked&&!nav.mapInFlight&&nav.jpeg!=null){Text("Start navigation")}
    if(nav.route!=null||nav.busy)OutlinedButton(onClick={NavSession.stop();searchMessage=""},modifier=Modifier.fillMaxWidth()){Text(if(nav.guidance.state==4)"Done" else if(nav.busy)"Cancel" else "Stop / clear route")}
    val message=if(quota.blocked)quota.message else if(searchMessage.isNotBlank())searchMessage else if(nav.mapInFlight&&nav.jpeg==null)"Preparing map…" else nav.message.takeUnless{it=="Choose a destination"||it=="Route ready"||it=="Navigating"}.orEmpty()
    if(message.isNotBlank())Text(message,color=if(quota.blocked||nav.guidance.state==5)MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurface)
    if(nav.navAck==false)Text("Display is not accepting navigation. Check v1.3 firmware.",color=MaterialTheme.colorScheme.error)
    if(debug){HorizontalDivider();Text("Development diagnostics");Text("NAV: ${NavSession.wireLine().trim()}\nMap frames acknowledged: ${nav.frames}\nTransfer latency: ${nav.latency} ms\nGPS age: ${state.fixAgeMs} ms\nTCP: ${state.tcp}")}
}
