package com.ridecast.gpssender.navigation

import org.junit.Assert.*
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

class MapControlsTest {
    @Test fun adaptiveBoundaries() {
        val cap=1000L
        val cases=listOf(0L to 2000L,499L to 2000L,500L to 5000L,800L to 10000L,900L to 30000L,949L to 30000L,950L to null,979L to null,1000L to null)
        for ((used,expected) in cases) assertEquals(expected,AdaptiveRefreshController.intervalMs(used,cap))
    }
    @Test fun cancellationClosesActiveConnection() {
        val token=MapIoCancellation();val latch=CountDownLatch(1)
        token.attach{latch.countDown()};token.cancel()
        assertTrue(latch.await(2,TimeUnit.SECONDS))
        assertTrue(runCatching{token.check()}.isFailure)
    }
    @Test fun cancellationPreventsLateConnection() {
        val token=MapIoCancellation();token.cancel();var closed=false
        assertTrue(runCatching{token.attach{closed=true}}.isFailure);assertTrue(closed)
    }
}
