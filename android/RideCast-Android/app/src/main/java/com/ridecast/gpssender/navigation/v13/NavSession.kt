package com.ridecast.gpssender.navigation.v13
import android.content.Context
import android.os.SystemClock
import com.ridecast.gpssender.navigation.MapIoCancellation
import com.ridecast.gpssender.data.RideCastRepository as Repo
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.sync.withLock
import kotlin.math.*

data class NavUi(val destination:Destination?=null,val route:Route?=null,val guidance:Guidance=Guidance(),val message:String="Choose a destination",val frames:Int=0,val latency:Long=0,val busy:Boolean=false,val mapInFlight:Boolean=false,val jpeg:ByteArray?=null,val viewport:Viewport?=null,val navAck:Boolean?=null)
/** Process-local navigation session; the existing GPS foreground service owns transport. */
object NavSession {
    private val scope=CoroutineScope(SupervisorJob()+Dispatchers.Main.immediate)
    private val mutable=MutableStateFlow(NavUi());val state=mutable.asStateFlow()
    private var job:Job?=null;private var mapJob:Job?=null;private var generation=0
    private var mapCancellation:MapIoCancellation?=null
    private val frameMutex=kotlinx.coroutines.sync.Mutex()
    private var context:Context?=null;private var host=""
    @Volatile private var wire=Guidance()
    fun wireLine():String=wire.wire()
    fun reportAck(accepted:Boolean){mutable.value=mutable.value.copy(navAck=accepted)}
    private fun cancelFrames(){mapCancellation?.cancel();mapJob?.cancel()}
    fun stopIfRunning(){if(mutable.value.route!=null||mutable.value.busy)stop()}
    fun stop(){generation++;job?.cancel();cancelFrames();wire=Guidance();mutable.value=NavUi(message="Navigation stopped",mapInFlight=frameMutex.isLocked)}
    private fun update(g:Guidance,msg:String?=null){wire=g;mutable.value=mutable.value.copy(guidance=g,message=msg?:mutable.value.message)}
    private fun point():Point? { val f=Repo.state.value.fix?:return null;return if(f.age(SystemClock.elapsedRealtime())<=3000 && f.accuracyM<=100)Point(f.latitude,f.longitude)else null }
    fun prepare(ctx:Context,hostName:String,d:Destination) {
        stop();val token=generation;context=ctx.applicationContext;host=hostName
        mutable.value=NavUi(destination=d,message="Calculating route…",busy=true)
        job=scope.launch { try{val p=point()?:error("Start GPS and wait for an accurate location");val r=RouteProvider.route(ctx,p,d.point);Viewport.preview(r);if(token!=generation)return@launch;mutable.value=mutable.value.copy(route=r,busy=false);update(Guidance(1,0,0,r.distance.roundToInt(),r.seconds.roundToInt()),"Route ready");sendFrames(token,false)}catch(e:CancellationException){throw e}catch(e:Exception){if(token==generation)mutable.value=mutable.value.copy(busy=false,message=e.message?:"Could not calculate route")}}
    }
    fun start(){if(mutable.value.guidance.state!=1||mutable.value.mapInFlight||mutable.value.jpeg==null)return;val initial=mutable.value.route?:return;val d=mutable.value.destination?:return;val ctx=context?:return;val token=generation+1
        if(DemoQuota.refresh(ctx).blocked){halt(DemoQuota.status.value.message);return}
        if(point()==null){mutable.value=mutable.value.copy(message="Waiting for accurate GPS");return}
        generation=token;job?.cancel();cancelFrames();update(Guidance(2,1,0,initial.distance.roundToInt(),initial.seconds.roundToInt()),"Navigating")
        sendFrames(token,true)
        job=scope.launch {var route=initial;var previous:Double?=null;var off=0;var lastReroute=0L;var lastFixStamp=-1L
            while(isActive&&token==generation){
                if(DemoQuota.refresh(ctx).blocked){halt(DemoQuota.status.value.message);break}
                if(!Repo.state.value.running){stop();break}
                val p=point();val stamp=Repo.state.value.fix?.elapsedMs?:-1L
                if(p==null){lastFixStamp=-1L;off=0;update(Guidance(5),"GPS unavailable");delay(500);continue}
                if(stamp==lastFixStamp){delay(250);continue};lastFixStamp=stamp
                val m=RouteMath.match(route,p,previous);val acc=Repo.state.value.fix?.accuracyM?:100.0
                if(m.deviation>maxOf(40.0,acc*2)){off++;update(Guidance(5),"Off route — waiting for reliable fix")}else{off=0;previous=maxOf((previous?:0.0)-10,m.along);if(route.length-m.along<30&&acc<=35&&RouteMath.distance(p,d.point)<maxOf(30.0,acc)){update(Guidance(4,8),"Destination reached");cancelFrames();break};update(RouteMath.progress(route,m),"Navigating")}
                if(off>=3&&SystemClock.elapsedRealtime()-lastReroute>=15000){lastReroute=SystemClock.elapsedRealtime();update(Guidance(3),"Recalculating route…");try{val r=RouteProvider.route(ctx,p,d.point);if(token!=generation)return@launch;route=r;previous=null;off=0;mutable.value=mutable.value.copy(route=r,jpeg=null,viewport=null);update(Guidance(2,1,0,r.distance.roundToInt(),r.seconds.roundToInt()),"New route")}catch(e:CancellationException){throw e}catch(e:Exception){halt(e.message?:"Reroute failed");break}}
                delay(500)
            }
        }
    }
    private fun halt(message:String){generation++;job?.cancel();cancelFrames();wire=Guidance(5);mutable.value=mutable.value.copy(guidance=wire,message=message,busy=false)}
    private fun sendFrames(token:Int,follow:Boolean){
        val ctx=context?:return
        cancelFrames()
        mapJob=scope.launch {
            var last:Point?=null;var lastRoute:Route?=null;var lastAt=0L;var lastRenderAt=0L
            while(isActive&&generation==token){
                if(DemoQuota.refresh(ctx).blocked){halt(DemoQuota.status.value.message);break}
                val route=mutable.value.route?:break;val p=point();val now=SystemClock.elapsedRealtime()
                if(follow&&p==null){delay(1000);continue}
                val moved=follow&&p!=null&&last!=null&&RouteMath.distance(p,last!!)>35
                val refresh=route!==lastRoute||(follow&& (last==null||(now-lastRenderAt>=15000&&moved)||now-lastRenderAt>=60000))
                // The H7 marks maps stale after 25 seconds. Resend the already rendered image
                // when stationary; this consumes no network tile requests.
                if(refresh||now-lastAt>=15000){
                    try {
                        val result=frameMutex.withLock {
                            ensureActive();if(generation!=token)throw CancellationException("Old route")
                            val cancellation=MapIoCancellation();mapCancellation=cancellation
                            mutable.value=mutable.value.copy(mapInFlight=true)
                            try {
                                val existing=mutable.value
                                val frame=if(refresh||existing.jpeg==null||existing.viewport==null){
                                    withContext(Dispatchers.IO){RouteRaster.render(ctx,route,if(follow)p else null,cancellation)}.also{lastRenderAt=SystemClock.elapsedRealtime();last=p;lastRoute=route}
                                }else existing.viewport to existing.jpeg
                                ensureActive();if(generation!=token)throw CancellationException("Old route")
                                if(DemoQuota.refresh(ctx).blocked)error(DemoQuota.status.value.message)
                                // A reroute during rendering must not send a map for the old route.
                                if(mutable.value.route!==route)return@withLock null
                                val (view,jpg)=frame
                                val latency=RouteRaster.send(ctx,host,view,jpg,cancellation)
                                ensureActive();if(generation!=token)throw CancellationException("Old route")
                                if(mutable.value.route!==route)return@withLock null
                                mutable.value=mutable.value.copy(jpeg=jpg,viewport=view,frames=mutable.value.frames+1,latency=latency)
                                latency
                            }finally {
                                if(mapCancellation===cancellation){mapCancellation=null;mutable.value=mutable.value.copy(mapInFlight=false)}
                            }
                        }
                        if(result==null){lastRoute=null;continue}
                        lastAt=SystemClock.elapsedRealtime()
                    }catch(e:CancellationException){throw e}catch(e:Exception){if(generation==token)halt(e.message?:"Map transfer unavailable");break}
                }
                delay(1000)
            }
        }
    }
}
