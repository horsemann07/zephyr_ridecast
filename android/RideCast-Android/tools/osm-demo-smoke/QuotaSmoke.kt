import android.content.Context
import com.ridecast.gpssender.navigation.*
import com.ridecast.gpssender.navigation.v13.*
fun main(){
 for(index in 0..2){
    val c=Context();repeat(949){DemoQuota.reserve(c,index)}
    check(!DemoQuota.refresh(c).blocked);DemoQuota.reserve(c,index)
    check(DemoQuota.refresh(c).blocked);check(DemoQuota.refresh(c).counts[index]==950L)
    for(i in 0..2)check(runCatching{DemoQuota.reserve(c,i)}.isFailure)
 }
 val d=Context();DemoQuota.lockout(d,"Provider limit");check(DemoQuota.refresh(d).blocked);check(runCatching{DemoQuota.reserve(d,1)}.isFailure)
 println("PASS: 949/950 each service, cross-service lockout, persisted provider lockout (mock preferences)")
}
