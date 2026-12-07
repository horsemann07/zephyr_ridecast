package com.ridecast.gpssender.infotainment

/** Printable ASCII only for the current embedded font. Delimiters are reserved. */
object InfoWire {
    const val MAX = 124
    const val MTU = MAX + 3
    fun field(value: String, limit: Int): String = value.map { if (it in ' '..'~' && it != '|') it else '?' }.joinToString("").take(limit)
    fun encode(vararg fields: String): ByteArray = fields.joinToString("|").toByteArray(Charsets.US_ASCII).also {
        require(it.isNotEmpty() && it.size <= MAX && it.all { b -> b.toInt() in 32..126 })
    }
    fun parse(bytes: ByteArray): List<String>? = if(bytes.isNotEmpty() && bytes.size <= MAX && bytes.all { it.toInt() in 32..126 }) bytes.toString(Charsets.US_ASCII).split('|') else null
}
