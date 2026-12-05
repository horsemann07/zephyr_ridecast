import com.ridecast.gpssender.navigation.*
import com.ridecast.gpssender.navigation.v13.*
import com.ridecast.gpssender.model.*
import kotlin.math.*
fun main(){
 val a=Point(17.385,78.4867);val b=Point(17.386,78.49);val c=Point(17.39,78.491)
 val pts=listOf(a,b,c);val cum=RouteMath.cumulative(pts);val r=Route(pts,cum,listOf(Step(cum[1],3,"Road",10.0)),cum.last(),100.0)
 val v=Viewport.preview(r);for(p in pts){check(v.x(p) in 0f..480f && v.y(p) in 0f..272f)}
 val f=Viewport.follow(a);check(abs(f.x(a)-240)<.01f&&abs(f.y(a)-136)<.01f)
 val t=OsmGeometry.tiles(f);check(t.x1>=t.x0&&t.y1>=t.y0);check(t.right>t.left&&t.bottom>t.top)
 check(OsmGeometry.worldY(17.39,t.zoom)<OsmGeometry.worldY(17.385,t.zoom))
 val g=GeoFrame(f.lat,f.lon,f.latSpan,f.lonSpan);check(MapWire.header(byteArrayOf(1,2,3),g).size==32)
 for(lat in listOf(-70.0,-30.0,0.0,17.385,45.0,70.0))for(lon in listOf(-170.0,0.0,78.4867,170.0)){val p=Point(lat,lon);val w=Viewport.follow(p);val tile=OsmGeometry.tiles(w);check((tile.x1-tile.x0+1)*(tile.y1-tile.y0+1)<=16)}
 check(RouteMath.progress(r,RouteMath.match(r,a)).turn==3)
 check(RouteMath.progress(r,RouteMath.match(r,c)).remaining==0)
 check((0..13).map{OrsManeuver.turn(it)}==listOf(2,3,2,3,6,7,1,5,5,4,8,1,6,7))
 check(AdaptiveRefreshController.intervalMs(949,1000)==30000L);check(AdaptiveRefreshController.intervalMs(950,1000)==null)
 check(runCatching{Viewport.preview(Route(listOf(a,Point(20.0,80.0)),listOf(0.0,1000.0),emptyList(),1000.0,100.0))}.isFailure)
 println("PASS: viewport bounds and tile coverage, RCM2 header, route progress, maneuver mapping, quota boundaries")
}
