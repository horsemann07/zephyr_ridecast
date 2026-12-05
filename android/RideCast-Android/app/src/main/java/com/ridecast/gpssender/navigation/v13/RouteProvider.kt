package com.ridecast.gpssender.navigation.v13

import android.content.Context
import android.content.pm.PackageManager
import com.ridecast.gpssender.network.InternetNetwork
import android.net.Uri
import com.ridecast.gpssender.data.RideCastRepository
import org.json.JSONObject
import org.json.JSONArray
import java.net.URL
import java.net.HttpURLConnection
import java.io.ByteArrayOutputStream
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlin.coroutines.coroutineContext

data class Destination(val name:String,val point:Point)
object RouteProvider {
    private const val BASE="https://api.heigit.org"
    private fun key(context:Context):String {
        val meta=context.packageManager.getApplicationInfo(context.packageName,PackageManager.GET_META_DATA).metaData
        return meta?.getString("com.ridecast.ORS_API_KEY").orEmpty().trim().also {
            require(it.isNotBlank()){ "Navigation service is not configured in this build (ORS_API_KEY)." }
        }
    }
    internal suspend fun connection(context:Context,url:URL):InternetNetwork.Lease {
        require(url.protocol=="https" && url.host in setOf("api.heigit.org","tile.openstreetmap.org"))
        val lease=InternetNetwork.open(context,url)
        try {
            lease.connection.apply {
                connectTimeout=5000;readTimeout=7000;instanceFollowRedirects=false
                setRequestProperty("User-Agent","Navyantra-RideCast/1.3.2 (Android; com.ridecast.gpssender)")
            }
            return lease
        } catch(e:Exception){lease.close();throw e}
    }
    internal fun read(c:HttpURLConnection,limit:Int):ByteArray=c.inputStream.use{input->
        val out=ByteArrayOutputStream();val b=ByteArray(8192)
        while(true){val n=input.read(b);if(n<0)break;check(out.size()+n<=limit){"Response too large"};out.write(b,0,n)};out.toByteArray()
    }
    internal fun validateStatus(context:Context,code:Int,service:Int){
        if(code==429){val msg="${DemoQuota.names[service]} service limit reached. All online map requests stopped until next month.";DemoQuota.lockout(context,msg);error(msg)}
        check(code==200){when(code){401,403->"${DemoQuota.names[service]} access refused. Check developer API key or provider access.";404->"${DemoQuota.names[service]} service or route unavailable";else->"${DemoQuota.names[service]} HTTP $code"}}
    }
    private val requests=Mutex()
    private suspend fun fetch(context:Context,url:URL,service:Int,body:String?=null):JSONObject = requests.withLock {
        coroutineContext.ensureActive()
        val token=key(context);val lease=connection(context,url);val c=lease.connection
        try {
            c.setRequestProperty("Authorization",token)
            c.setRequestProperty("Accept","application/json, application/geo+json")
            if(body!=null){c.requestMethod="POST";c.doOutput=true;c.setRequestProperty("Content-Type","application/json")}
            DemoQuota.reserve(context,service)
            if(body!=null)c.outputStream.use{it.write(body.toByteArray(Charsets.UTF_8))}
            validateStatus(context,c.responseCode,service)
            JSONObject(String(read(c,4*1024*1024),Charsets.UTF_8))
        } catch(e:java.io.IOException){error("${DemoQuota.names[service]} unavailable. Check mobile internet.")} finally{lease.close()}
    }
    private fun coord(a:JSONArray):Point=Point(a.getDouble(1),a.getDouble(0)).also{require(it.lat in -80.0..80.0 && it.lon in -179.9..179.9){"Location outside supported demo area"}}
    suspend fun search(context:Context,query:String):List<Destination> = withContext(Dispatchers.IO){
        check(!DemoQuota.refresh(context).blocked){DemoQuota.status.value.message}
        val pair=query.split(',').map{it.trim().toDoubleOrNull()}
        if(pair.size==2&&pair[0]!=null&&pair[1]!=null&&pair[0]!! in -80.0..80.0&&pair[1]!! in -179.9..179.9)return@withContext listOf(Destination(query,Point(pair[0]!!,pair[1]!!)))
        val builder=Uri.parse("$BASE/pelias/v1/search").buildUpon().appendQueryParameter("text",query.trim()).appendQueryParameter("size","5")
        val state=RideCastRepository.state.value
        if(state.fresh)state.fix?.let{builder.appendQueryParameter("focus.point.lat",it.latitude.toString()).appendQueryParameter("focus.point.lon",it.longitude.toString())}
        val url=URL(builder.build().toString())
        coroutineContext.ensureActive()
        val arr=fetch(context,url,0).getJSONArray("features")
        (0 until minOf(5,arr.length())).map{ i->val f=arr.getJSONObject(i);Destination(f.getJSONObject("properties").getString("label"),coord(f.getJSONObject("geometry").getJSONArray("coordinates")))}
    }
    suspend fun route(context:Context,from:Point,to:Point):Route=withContext(Dispatchers.IO){
        val body=JSONObject().put("coordinates",JSONArray().put(JSONArray().put(from.lon).put(from.lat)).put(JSONArray().put(to.lon).put(to.lat))).put("instructions",true).put("language","en").put("units","m")
        coroutineContext.ensureActive()
        val root=fetch(context,URL("$BASE/openrouteservice/v2/directions/driving-car/geojson"),1,body.toString())
        val features=root.getJSONArray("features");require(features.length()>0){"No driving route found"}
        val f=features.getJSONObject(0);val arr=f.getJSONObject("geometry").getJSONArray("coordinates")
        require(arr.length() in 2..50000){"Route too complex for demo"}
        val points=(0 until arr.length()).map{coord(arr.getJSONArray(it))}
        val cum=RouteMath.cumulative(points);require(cum.last()>1){"Destination is too close"}
        val props=f.getJSONObject("properties");val summary=props.getJSONObject("summary")
        val dist=summary.getDouble("distance");val seconds=summary.getDouble("duration");require(dist.isFinite()&&dist in 1.0..100000000.0&&seconds.isFinite()&&seconds in 0.0..604800.0)
        val steps=mutableListOf<Step>();val segments=props.getJSONArray("segments")
        for(i in 0 until segments.length()){
            val a=segments.getJSONObject(i).getJSONArray("steps")
            for(j in 0 until a.length()){
                val st=a.getJSONObject(j);val index=st.getJSONArray("way_points").getInt(0);require(index in points.indices)
                val type=st.getInt("type");if(type==11)continue // depart is not the next maneuver
                steps.add(Step(cum[index],OrsManeuver.turn(type),st.optString("name"),st.optDouble("duration",0.0)))
            }
        }
        Route(points,cum,steps.sortedBy{it.at},dist,seconds)
    }
}
