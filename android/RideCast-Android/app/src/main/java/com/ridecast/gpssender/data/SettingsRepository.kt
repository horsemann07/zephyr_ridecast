package com.ridecast.gpssender.data

import android.content.Context
import androidx.datastore.preferences.core.*
import androidx.datastore.preferences.preferencesDataStore
import com.ridecast.gpssender.model.Settings
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.catch
import java.io.IOException

private val Context.store by preferencesDataStore("ridecast_settings")
class SettingsRepository(context: Context) {
    private val data = context.applicationContext.store
    private val host = stringPreferencesKey("host")
    private val port = intPreferencesKey("port")
    private val interval = longPreferencesKey("interval")
    private val reconnect = booleanPreferencesKey("reconnect")
    private val background = booleanPreferencesKey("background")
    val settings = data.data.catch { if (it is IOException) emit(emptyPreferences()) else throw it }.map { p ->
        Settings(p[host] ?: "192.168.4.1", p[port] ?: 4242, p[interval] ?: 1000, p[reconnect] ?: true, p[background] ?: true).let { if (it.valid()) it else Settings() }
    }
    suspend fun save(s: Settings) {
        require(s.valid())
        data.edit { p -> p[host]=s.host; p[port]=s.port; p[interval]=s.intervalMs; p[reconnect]=s.autoReconnect; p[background]=s.keepBackground }
    }
}
