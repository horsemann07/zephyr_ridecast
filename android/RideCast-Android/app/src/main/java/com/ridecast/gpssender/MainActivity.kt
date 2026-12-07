package com.ridecast.gpssender

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.provider.Settings as AndroidSettings
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.compose.runtime.getValue
import com.ridecast.gpssender.network.LocalVehicleWifi
import com.ridecast.gpssender.ui.RideCastApp
import com.ridecast.gpssender.ui.RideCastTheme
import com.ridecast.gpssender.viewmodel.RideCastViewModel
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class MainActivity : ComponentActivity() {
    private fun handleCallIntent(i:Intent?){val request=i?:return;if(request.action==Intent.ACTION_DIAL || request.getBooleanExtra("openCalls",false)) com.ridecast.gpssender.infotainment.PhoneHub.dialRequest.value=request.data?.schemeSpecificPart?:""}
    override fun onNewIntent(intent:Intent){super.onNewIntent(intent);setIntent(intent);handleCallIntent(intent)}
    private val vm by viewModels<RideCastViewModel>()
    private val location = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        if (hasLocation()) requestNotifications() else Toast.makeText(this,"Allow precise location to stream GPS",Toast.LENGTH_LONG).show()
    }
    private val notifications = registerForActivityResult(ActivityResultContracts.RequestPermission()) { if(hasLocation()) vm.start() }
    private fun hasLocation() = ContextCompat.checkSelfPermission(this,Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED
    private fun start() { LocalVehicleWifi.resumeForStart(this,vm.settings.value.host); if(hasLocation()) requestNotifications() else location.launch(arrayOf(Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION)) }
    private fun requestNotifications() {
        if(Build.VERSION.SDK_INT>=33 && ContextCompat.checkSelfPermission(this,Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED) notifications.launch(Manifest.permission.POST_NOTIFICATIONS) else vm.start()
    }
    private fun wifi() { startActivity(Intent(if(Build.VERSION.SDK_INT>=29) AndroidSettings.Panel.ACTION_WIFI else AndroidSettings.ACTION_WIFI_SETTINGS)) }
    private fun share() {
        val fmt=SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS",Locale.US)
        val text=vm.state.value.events.asReversed().joinToString("\n") { "${fmt.format(Date(it.at))} [${it.tag}] ${it.message}" }
        startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT,text),"Share diagnostic logs (contains GPS data)"))
    }
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        com.ridecast.gpssender.infotainment.PhoneHub.init(this)
        handleCallIntent(intent)
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(0xFF081A35.toInt()),
            navigationBarStyle = SystemBarStyle.dark(0xFF081A35.toInt())
        )
        setContent { RideCastTheme {
            val state by vm.state.collectAsStateWithLifecycle(); val settings by vm.settings.collectAsStateWithLifecycle()
            RideCastApp(state,settings,::start,vm::stop,::wifi,vm::save,vm::clearLogs,::share)
        } }
    }
    override fun onResume() {
        super.onResume()
        LocalVehicleWifi.foreground(this,vm.settings.value.host)
    }
    override fun onPause() {
        LocalVehicleWifi.background()
        super.onPause()
    }
    override fun onStop() { super.onStop(); if(!isChangingConfigurations && !vm.settings.value.keepBackground && vm.state.value.running) vm.stop() }
}
