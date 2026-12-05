import com.ridecast.gpssender.navigation.*
import java.io.File
fun main(args: Array<String>) {
    val image=File(args[0]).readBytes();File(args[1]).writeBytes(MapWire.header(image))
    val cap=70000L
    listOf(0L to 2000L,34999L to 2000L,35000L to 5000L,56000L to 10000L,63000L to 30000L,66500L to 60000L).forEach { (n,ms)->check(AdaptiveRefreshController.intervalMs(n,cap)==ms) }
    check(AdaptiveRefreshController.intervalMs(68600,cap)==null)
    check(runCatching { MapWire.header(ByteArray(MapWire.MAX_BYTES+1)) }.isFailure)
    println("Kotlin wire header and adaptive quota boundary tests passed")
}
