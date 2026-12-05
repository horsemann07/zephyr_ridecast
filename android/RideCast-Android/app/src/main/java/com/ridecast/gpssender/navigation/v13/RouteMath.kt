package com.ridecast.gpssender.navigation.v13
import kotlin.math.*

data class Point(val lat:Double,val lon:Double)
data class Step(val at:Double,val turn:Int,val name:String,val duration:Double)
data class Route(val points:List<Point>,val cumulative:List<Double>,val steps:List<Step>,val distance:Double,val seconds:Double) { val length get()=cumulative.last() }
data class Match(val along:Double,val deviation:Double)
object RouteMath {
    private fun x(p:Point, origin:Point)= (p.lon-origin.lon)*111195.0*cos(Math.toRadians(origin.lat))
    private fun y(p:Point, origin:Point)= (p.lat-origin.lat)*111195.0
    fun distance(a:Point,b:Point)=hypot(x(a,b),y(a,b))
    fun cumulative(points:List<Point>):List<Double> { var d=0.0;return points.mapIndexed { i,p -> if(i>0)d+=distance(points[i-1],p);d } }
    fun match(route:Route,p:Point,previous:Double?=null):Match {
        var best=Match(0.0,Double.POSITIVE_INFINITY)
        for(i in 1 until route.points.size) {
            if(previous!=null && (route.cumulative[i]<previous-80 || route.cumulative[i-1]>previous+800)) continue
            val a=route.points[i-1];val b=route.points[i];val ax=x(a,p);val ay=y(a,p);val dx=x(b,p)-ax;val dy=y(b,p)-ay
            val t=if(dx*dx+dy*dy<1e-8)0.0 else (-(ax*dx+ay*dy)/(dx*dx+dy*dy)).coerceIn(0.0,1.0)
            val d=hypot(ax+t*dx,ay+t*dy)
            if(d<best.deviation)best=Match(route.cumulative[i-1]+t*(route.cumulative[i]-route.cumulative[i-1]),d)
        }
        return best
    }
    fun progress(route:Route,m:Match): Guidance {
        val next=route.steps.firstOrNull{it.at>=m.along-5} ?: Step(route.length,8,"Destination",0.0)
        val remaining=((route.length-m.along).coerceAtLeast(0.0)/route.length*route.distance).roundToInt()
        val seconds=((route.length-m.along).coerceAtLeast(0.0)/route.length*route.seconds).roundToInt()
        return Guidance(2,next.turn,((next.at-m.along).coerceAtLeast(0.0)/route.length*route.distance).roundToInt().coerceAtMost(remaining),remaining,seconds,next.name)
    }
}
data class Guidance(val state:Int=0,val turn:Int=0,val next:Int=0,val remaining:Int=0,val seconds:Int=0,val road:String="") {
    fun wire()="NAV1,$state,$turn,$next,$remaining,$seconds\n"
}
