package com.ridecast.gpssender.protocol

import com.ridecast.gpssender.model.Fix
import kotlin.math.roundToLong

object Loc1Protocol {
    fun encode(fix: Fix, nowMs: Long): String {
        val age = fix.age(nowMs)
        require(age <= 3000) { "GPS fix stale" }
        require(fix.latitude.isFinite() && fix.latitude in -90.0..90.0 && fix.longitude.isFinite() && fix.longitude in -180.0..180.0)
        val speed = fix.speedMps ?: 0.0
        val heading = fix.bearing ?: 0.0
        require(speed.isFinite() && speed in 0.0..100.0) { "Speed outside LOC1 range" }
        require(heading.isFinite() && fix.accuracyM.isFinite() && fix.accuracyM in 0.0..1000.0) { "Invalid heading or accuracy" }
        val bearing = ((heading % 360.0 + 360.0) % 360.0 * 100).roundToLong() % 36000
        return listOf("LOC1", (fix.latitude*1e7).roundToLong(), (fix.longitude*1e7).roundToLong(), (speed*100).roundToLong(), bearing, (fix.accuracyM*100).roundToLong(), age).joinToString(",") + "\n"
    }
    fun isAck(line: String?) = line == "OK"
}
