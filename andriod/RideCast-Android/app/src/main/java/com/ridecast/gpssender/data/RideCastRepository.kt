package com.ridecast.gpssender.data

import com.ridecast.gpssender.model.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update

object RideCastRepository {
    private val mutable = MutableStateFlow(RideState())
    val state = mutable.asStateFlow()
    fun update(transform: (RideState) -> RideState) = mutable.update(transform)
    fun log(tag: String, text: String) = update { it.copy(events = (listOf(Event(System.currentTimeMillis(),tag,text)) + it.events).take(250)) }
    fun clearLogs() = update { it.copy(events = emptyList()) }
    fun start() { mutable.value = RideState(running = true); log("SYS", "Streaming session started") }
    fun stop() = update { it.copy(running = false, wifi = Link.IDLE, tcp = Link.IDLE, fix = null, fixAgeMs = Long.MAX_VALUE, localIp = "—") }
}
