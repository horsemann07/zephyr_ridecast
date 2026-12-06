import com.ridecast.gpssender.infotainment.InfoWire
fun main(){
 check(InfoWire.parse(InfoWire.encode("CALL","1","Alex","24"))==listOf("CALL","1","Alex","24"))
 check(InfoWire.field("A|β\n",8)=="A???")
 check(InfoWire.parse(byteArrayOf(0))==null)
 check(runCatching{InfoWire.encode("x".repeat(125))}.isFailure)
 check(InfoWire.encode("ART","65535","3150","5a".repeat(50)).size<=124)
 check(InfoWire.encode("MEDIA","1","x".repeat(40),"y".repeat(32),"86400","86400",Long.MAX_VALUE.toString(),"65535").size<=124)
 check(InfoWire.encode("REPLY","65535","WhatsApp: "+"x".repeat(54)).size<=124)
 check(InfoWire.parse(InfoWire.encode("CAP","1","0"))==listOf("CAP","1","0"))
 println("Kotlin companion wire smoke tests passed")
}
