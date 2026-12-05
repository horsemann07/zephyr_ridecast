package com.ridecast.gpssender.protocol

import com.ridecast.gpssender.model.Fix
import org.junit.Assert.*
import org.junit.Test

class Loc1ProtocolTest {
    private val fix=Fix(17.4373728,78.3665296,0.0,0.0,3.0,1000)
    @Test fun knownFirmwareVector() { assertEquals("LOC1,174373728,783665296,0,0,300,51\n",Loc1Protocol.encode(fix,1051)) }
    @Test fun speedAndHeadingUnits() { assertEquals("LOC1,174373728,783665296,1000,9000,300,100\n",Loc1Protocol.encode(fix.copy(speedMps=10.0,bearing=90.0),1100)) }
    @Test fun wrapHeading() { assertTrue(Loc1Protocol.encode(fix.copy(bearing=359.999),1000).contains(",0,0,300,0")) }
    @Test fun acceptsBoundaryAge() { assertTrue(Loc1Protocol.encode(fix,4000).endsWith(",3000\n")) }
    @Test(expected=IllegalArgumentException::class) fun rejectsStale() { Loc1Protocol.encode(fix,4001) }
    @Test(expected=IllegalArgumentException::class) fun rejectsOverspeed() { Loc1Protocol.encode(fix.copy(speedMps=101.0),1000) }
    @Test fun ackExact() { assertTrue(Loc1Protocol.isAck("OK")); assertFalse(Loc1Protocol.isAck("OKAY")); assertFalse(Loc1Protocol.isAck(null)) }
}
