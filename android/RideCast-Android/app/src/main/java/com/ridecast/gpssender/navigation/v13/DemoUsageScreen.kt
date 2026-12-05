package com.ridecast.gpssender.navigation.v13
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive

@Composable fun DemoUsageScreen(){
    val c=LocalContext.current.applicationContext
    val status by DemoQuota.status.collectAsState()
    LaunchedEffect(c){while(isActive){DemoQuota.refresh(c);delay(1000)}}
    Text("Demo usage",style=MaterialTheme.typography.titleLarge)
    for(i in DemoQuota.names.indices){
        val count=status.counts[i]
        Text("${DemoQuota.names[i]}: $count / ${DemoQuota.STOP}")
        LinearProgressIndicator(progress={(count.toFloat()/DemoQuota.STOP).coerceIn(0f,1f)},modifier=Modifier.fillMaxWidth())
    }
    Text(if(status.blocked)status.message else "95% cutoff active · 1,000 per service/month")
    Text("Counts actual network attempts, including failures. Cached tiles are free of new requests. Local counters reset monthly (India time).",style=MaterialTheme.typography.bodySmall)
}
