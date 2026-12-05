package com.ridecast.gpssender.navigation.v13

import android.content.Context
import com.ridecast.gpssender.navigation.MapQuotaManager
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import java.time.YearMonth
import java.time.ZoneId

/** Local, conservative per-install budget; not an account-wide provider quota. */
object DemoQuota {
    const val LIMIT = 1000L
    const val STOP = LIMIT * 95 / 100
    val names = listOf("Geocoding", "Routes", "OSM tiles")
    data class Status(val counts:List<Long> = listOf(0,0,0), val message:String="") {
        val blocked get() = message.isNotEmpty()
    }
    private val mutable=MutableStateFlow(Status());val status=mutable.asStateFlow()
    private val lock=Any()
    private fun month()=YearMonth.now(ZoneId.of("Asia/Kolkata")).toString()
    private fun prefs(c:Context)=c.getSharedPreferences("osm_demo_guard_v132",0)
    private fun managers(c:Context)=listOf(MapQuotaManager(c,"ors_search_v132"),MapQuotaManager(c,"ors_route_v132"),MapQuotaManager(c,"osm_tiles_v132"))
    fun refresh(c:Context):Status=synchronized(lock){
        val counts=managers(c).map{it.used()};val p=prefs(c)
        val reason=if(p.getString("month",null)==month())p.getString("reason","").orEmpty() else ""
        val index=counts.indexOfFirst{it>=STOP}
        Status(counts,if(index>=0) "${names[index]} reached the 95% demo limit. All map and routing requests stopped until next month." else reason).also{mutable.value=it}
    }
    fun reserve(c:Context,index:Int)=synchronized(lock){
        val s=refresh(c);check(!s.blocked){s.message};managers(c)[index].reserve(LIMIT);refresh(c)
    }
    fun lockout(c:Context,reason:String)=synchronized(lock){
        check(prefs(c).edit().putString("month",month()).putString("reason",reason).commit()){ "Cannot persist provider quota lockout" }
        refresh(c)
    }
}
