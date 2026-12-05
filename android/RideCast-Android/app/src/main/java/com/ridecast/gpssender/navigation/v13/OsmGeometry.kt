package com.ridecast.gpssender.navigation.v13
import kotlin.math.*

/** Latitude-linear viewport matching the existing H7 RCM2 projection. */
data class Viewport(val lat:Int,val lon:Int,val latSpan:Int,val lonSpan:Int) {
    fun x(p:Point)=((p.lon*1e7-lon)/lonSpan*480+240).toFloat()
    fun y(p:Point)=(136-(p.lat*1e7-lat)/latSpan*272).toFloat()
    companion object {
        fun follow(p:Point):Viewport=make(p,0.003,0.0)
        fun preview(r:Route):Viewport {
            val a=r.points.minOf{it.lat};val b=r.points.maxOf{it.lat};val c=r.points.minOf{it.lon};val d=r.points.maxOf{it.lon}
            return make(Point((a+b)/2,(c+d)/2),maxOf((b-a)*1.25,0.003),(d-c)*1.25)
        }
        private fun make(p:Point,minimumLat:Double,minimumLon:Double):Viewport {
            val aspect=480.0/272/cos(Math.toRadians(p.lat)).coerceAtLeast(.1)
            val h=maxOf(minimumLat,minimumLon/aspect);val w=h*aspect
            require(h<=1.0&&w<=1.0&&abs(p.lat)+h/2<80.0&&abs(p.lon)+w/2<180.0){"Route too wide for this demo display; choose a closer destination"}
            return Viewport((p.lat*1e7).roundToInt(),(p.lon*1e7).roundToInt(),(h*1e7).roundToInt(),(w*1e7).roundToInt())
        }
    }
}
object OsmGeometry {
    fun worldX(lon:Double,z:Int)= (lon+180)/360*(256.0*(1 shl z))
    fun worldY(lat:Double,z:Int):Double {val r=Math.toRadians(lat.coerceIn(-85.05112878,85.05112878));return (1-ln(tan(r)+1/cos(r))/PI)/2*(256.0*(1 shl z))}
    data class Tiles(val zoom:Int,val left:Double,val right:Double,val top:Double,val bottom:Double,val x0:Int,val x1:Int,val y0:Int,val y1:Int)
    fun tiles(v:Viewport):Tiles {
        val z=floor(log2(360.0*480/(256*(v.lonSpan/1e7)))).toInt().coerceIn(1,18)
        val l=worldX((v.lon-v.lonSpan/2.0)/1e7,z);val r=worldX((v.lon+v.lonSpan/2.0)/1e7,z)
        val t=worldY((v.lat+v.latSpan/2.0)/1e7,z);val b=worldY((v.lat-v.latSpan/2.0)/1e7,z)
        val x0=floor(l/256).toInt();val x1=ceil(r/256).toInt()-1;val y0=floor(t/256).toInt();val y1=ceil(b/256).toInt()-1
        require(x0>=0&&y0>=0&&x1<(1 shl z)&&y1<(1 shl z)&&x1-x0<=3&&y1-y0<=3){"Unsupported map viewport"}
        return Tiles(z,l,r,t,b,x0,x1,y0,y1)
    }
}
