import com.ridecast.gpssender.model.*
import com.ridecast.gpssender.protocol.Loc1Protocol
fun main() {
    val f = Fix(17.4373728,78.3665296,0.0,0.0,3.0,1000)
    check(Loc1Protocol.encode(f,1051)=="LOC1,174373728,783665296,0,0,300,51\n")
    check(Loc1Protocol.encode(f.copy(speedMps=10.0,bearing=90.0),1100)=="LOC1,174373728,783665296,1000,9000,300,100\n")
    check(Loc1Protocol.encode(f.copy(bearing=359.999),1000).endsWith(",0,0,300,0\n"))
    check(Loc1Protocol.encode(f,4000).endsWith(",3000\n"))
    check(runCatching { Loc1Protocol.encode(f,4001) }.isFailure)
    check(runCatching { Loc1Protocol.encode(f.copy(speedMps=101.0),1000) }.isFailure)
    check(Loc1Protocol.isAck("OK") && !Loc1Protocol.isAck("OKAY") && !Loc1Protocol.isAck(null))
    check(Settings().valid() && !Settings(host="192.168.4.999").valid())
    println("PASS: 8 protocol/settings smoke checks")
}
