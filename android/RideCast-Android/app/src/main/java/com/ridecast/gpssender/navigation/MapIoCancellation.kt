package com.ridecast.gpssender.navigation

import java.io.InterruptedIOException
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicReference

/** Cancels the current HTTP connection or map socket, without blocking the UI thread. */
class MapIoCancellation {
    private val cancelled = AtomicBoolean(false)
    private val closer = AtomicReference<(() -> Unit)?>(null)
    fun check() {
        if (cancelled.get() || Thread.currentThread().isInterrupted) throw InterruptedIOException("Map operation cancelled")
    }
    fun attach(close: () -> Unit) {
        closer.set(close)
        if (cancelled.get()) {
            closer.getAndSet(null)?.let { runCatching { it() } }
            check()
        }
    }
    fun detach() { closer.set(null) }
    fun cancel() {
        cancelled.set(true)
        closer.getAndSet(null)?.let { action ->
            Thread({ runCatching { action() } }, "RideCast-map-close").apply { isDaemon=true;start() }
        }
    }
    val isCancelled get() = cancelled.get()
}
