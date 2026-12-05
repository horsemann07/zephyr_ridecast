package com.ridecast.gpssender.viewmodel

import android.app.Application
import android.content.Intent
import androidx.core.content.ContextCompat
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.ridecast.gpssender.data.*
import com.ridecast.gpssender.model.Settings
import com.ridecast.gpssender.service.GpsTcpService
import kotlinx.coroutines.flow.*
import kotlinx.coroutines.launch

class RideCastViewModel(app: Application) : AndroidViewModel(app) {
    val state = RideCastRepository.state
    private val repo = SettingsRepository(app)
    val settings = repo.settings.stateIn(viewModelScope,SharingStarted.Eagerly,Settings())
    fun start() {
        val app = getApplication<Application>()
        try { ContextCompat.startForegroundService(app,Intent(app,GpsTcpService::class.java).setAction(GpsTcpService.START)) }
        catch(e: Exception) { RideCastRepository.update { it.copy(error=e.message ?: "Cannot start service") }; RideCastRepository.log("ERR",e.message ?: "Cannot start service") }
    }
    fun stop() { val app=getApplication<Application>(); app.stopService(Intent(app,GpsTcpService::class.java)) }
    fun save(value: Settings) { viewModelScope.launch { try { repo.save(value) } catch(e: Exception) { RideCastRepository.log("ERR",e.message ?: "Settings save failed") } } }
    fun clearLogs() = RideCastRepository.clearLogs()
}
