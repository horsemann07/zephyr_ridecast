package com.ridecast.gpssender.navigation

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32

data class GeoFrame(val latitudeE7: Int, val longitudeE7: Int, val latSpanE7: Int, val lonSpanE7: Int)

object MapWire {
    const val PORT = 4244
    const val WIDTH = 480
    const val HEIGHT = 272
    const val MAX_BYTES = 48 * 1024
    fun header(jpeg: ByteArray, geo: GeoFrame? = null): ByteArray {
        require(jpeg.size in 1..MAX_BYTES)
        val crc = CRC32().apply { update(jpeg) }.value
        val b = ByteBuffer.allocate(if (geo == null) 16 else 32).order(ByteOrder.BIG_ENDIAN)
            .put(byteArrayOf(82,67,77,if(geo==null) 49 else 50)).putShort(WIDTH.toShort()).putShort(HEIGHT.toShort())
            .putInt(jpeg.size).putInt(crc.toInt())
        if (geo != null) {
            require(geo.latSpanE7 in 100..10000000 && geo.lonSpanE7 in 100..10000000)
            require(kotlin.math.abs(geo.latitudeE7.toLong())*2+geo.latSpanE7 <= 1800000000L)
            require(kotlin.math.abs(geo.longitudeE7.toLong())*2+geo.lonSpanE7 <= 3600000000L)
            b.putInt(geo.latitudeE7).putInt(geo.longitudeE7).putInt(geo.latSpanE7).putInt(geo.lonSpanE7)
        }
        return b.array()
    }
}
object AdaptiveRefreshController {
    fun intervalMs(used: Long, limit: Long): Long? {
        require(limit > 0 && used >= 0)
        val percent = used.toDouble() / limit * 100.0
        return when {
            percent < 50 -> 2000L
            percent < 80 -> 5000L
            percent < 90 -> 10000L
            percent < 95 -> 30000L
            else -> null
        }
    }
}
