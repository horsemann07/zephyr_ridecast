package com.ridecast.gpssender.model

data class Settings(val host: String = "192.168.4.1", val port: Int = 4242, val intervalMs: Long = 1000, val autoReconnect: Boolean = true, val keepBackground: Boolean = true) {
    fun valid() = host.split('.').let { parts -> parts.size == 4 && parts.all { p -> p.isNotEmpty() && p.all { it in '0'..'9' } && p.toIntOrNull() in 0..255 } } && port in 1..65535 && intervalMs in 500..2000
}
data class Fix(val latitude: Double, val longitude: Double, val speedMps: Double?, val bearing: Double?, val accuracyM: Double, val elapsedMs: Long) {
    fun age(now: Long) = (now - elapsedMs).coerceAtLeast(0)
}
enum class Link { IDLE, WAITING, CONNECTING, CONNECTED, RETRYING, ERROR }
data class Event(val at: Long, val tag: String, val message: String)
data class RideState(
    val running: Boolean = false, val wifi: Link = Link.IDLE, val tcp: Link = Link.IDLE,
    val localIp: String = "—", val fix: Fix? = null, val fixAgeMs: Long = Long.MAX_VALUE,
    val sent: Long = 0, val ack: Long = 0, val failed: Long = 0, val reconnects: Long = 0,
    val lastAckAt: Long? = null, val rttMs: Long? = null, val error: String? = null,
    val events: List<Event> = emptyList()
) { val fresh get() = fix != null && fixAgeMs <= 3000; val healthy get() = running && tcp == Link.CONNECTED && fresh && lastAckAt != null && error == null }
