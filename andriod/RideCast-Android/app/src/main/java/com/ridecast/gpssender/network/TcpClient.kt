package com.ridecast.gpssender.network

import android.net.Network
import java.io.IOException
import java.net.InetSocketAddress
import java.net.Socket
import com.ridecast.gpssender.protocol.Loc1Protocol

class TcpClient {
    @Volatile private var socket: Socket? = null
    @Volatile private var shutdown = false
    @Synchronized fun connect(network: Network, host: String, port: Int) {
        close()
        if (shutdown) throw IOException("Session stopped")
        val s = network.socketFactory.createSocket()
        socket = s
        try { if (shutdown) throw IOException("Session stopped"); s.tcpNoDelay = true; s.soTimeout = 2000; s.connect(InetSocketAddress(host, port), 2500) }
        catch (e: Exception) { close(); throw e }
    }
    fun send(line: String, onSent: () -> Unit) {
        val s = socket ?: throw IOException("Not connected")
        s.getOutputStream().apply { write(line.toByteArray(Charsets.US_ASCII)); flush() }
        onSent()
        val reply = StringBuilder()
        val input = s.getInputStream()
        // Read one bounded ACK line; no BufferedReader read-ahead across messages.
        repeat(32) {
            val b = input.read()
            if (b < 0) throw IOException("ACK EOF")
            if (b == 10) {
                if (!Loc1Protocol.isAck(reply.toString().removeSuffix("\r"))) throw IOException("Unexpected ACK: $reply")
                return
            }
            reply.append(b.toChar())
        }
        throw IOException("ACK too long")
    }
    fun shutdown() { shutdown = true; close() }
    fun close() { val s = socket; socket = null; runCatching { s?.close() } }
}
