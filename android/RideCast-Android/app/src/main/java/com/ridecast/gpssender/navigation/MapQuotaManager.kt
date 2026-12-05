package com.ridecast.gpssender.navigation

import android.content.Context
import java.time.YearMonth
import java.time.ZoneId

/** Local estimate for the configured static image provider, not provider account usage.
 * One install only; no claim of an authoritative shared-cloud quota. */
class MapQuotaManager(context: Context, name: String = "map_quota_v1") {
    private val prefs = context.applicationContext.getSharedPreferences(name, Context.MODE_PRIVATE)
    companion object { private val lock = Any() }
    private fun period() = YearMonth.now(ZoneId.of("Asia/Kolkata")).toString()
    data class Counts(val attempts: Long, val downloads: Long, val failures: Long, val acknowledged: Long)
    fun snapshot(): Counts = synchronized(lock) {
        Counts(readLocked(), prefs.getLong("downloads", 0), prefs.getLong("failures", 0), prefs.getLong("acknowledged", 0))
    }
    fun recordDownload() = increment("downloads")
    fun recordFailure() = increment("failures")
    fun recordAck() = increment("acknowledged")
    private fun increment(field: String) = synchronized(lock) {
        readLocked()
        check(prefs.edit().putLong(field, prefs.getLong(field, 0) + 1).commit()) { "Cannot persist map statistics" }
    }
    fun used(): Long = synchronized(lock) { readLocked() }
    private fun readLocked(): Long {
        val month=period()
        if(prefs.getString("period",null)!=month) {
            check(prefs.edit().putString("period",month).putLong("used",0).putLong("downloads",0).putLong("failures",0).putLong("acknowledged",0).commit()) { "Cannot persist map quota" }
        }
        return prefs.getLong("used",0)
    }
    /** Reserve before each network attempt, including failed requests. */
    fun reserve(limit: Long): Long = synchronized(lock) {
        val n=readLocked()
        check(AdaptiveRefreshController.intervalMs(n,limit)!=null) { "Map allowance paused at 95%" }
        val next=n+1
        check(next <= (limit * 95L) / 100L) { "Map allowance paused at 95%" }
        check(prefs.edit().putLong("used",next).commit()) { "Cannot persist map quota" }
        next
    }
}
