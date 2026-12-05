package com.ridecast.gpssender.navigation.v13
import android.content.Context
import android.graphics.*
import com.ridecast.gpssender.navigation.GeoFrame
import com.ridecast.gpssender.navigation.MapTransferService
import com.ridecast.gpssender.navigation.MapIoCancellation
import com.ridecast.gpssender.navigation.MapRenderService
import kotlinx.coroutines.ensureActive
import kotlin.coroutines.coroutineContext
import kotlin.math.*

object RouteRaster {
    /** Draw only the current visible viewport. Reproject Mercator rows to RCM2 linear latitude. */
    suspend fun render(context:Context,route:Route,follow:Point?,token:MapIoCancellation):Pair<Viewport,ByteArray> {
        val v=follow?.let{Viewport.follow(it)}?:Viewport.preview(route)
        val t=OsmGeometry.tiles(v)
        val mosaic=Bitmap.createBitmap((t.x1-t.x0+1)*256,(t.y1-t.y0+1)*256,Bitmap.Config.ARGB_8888)
        val out=Bitmap.createBitmap(480,272,Bitmap.Config.ARGB_8888)
        try {
            val mc=Canvas(mosaic);val p=Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
            for(y in t.y0..t.y1)for(x in t.x0..t.x1){
                coroutineContext.ensureActive();token.check()
                val tile=OsmTileCache.tile(context,t.zoom,x,y,token)
                try{mc.drawBitmap(tile,((x-t.x0)*256).toFloat(),((y-t.y0)*256).toFloat(),null)}finally{tile.recycle()}
            }
            val canvas=Canvas(out)
            val left=floor(t.left-t.x0*256).toInt().coerceIn(0,mosaic.width-1)
            val right=ceil(t.right-t.x0*256).toInt().coerceIn(left+1,mosaic.width)
            val src=Rect(left,0,right,1);val dest=RectF(0f,0f,480f,1f)
            for(row in 0 until 272){
                val lat=(v.lat+(0.5-(row+.5)/272.0)*v.latSpan)/1e7
                val py=floor(OsmGeometry.worldY(lat,t.zoom)-t.y0*256).toInt().coerceIn(0,mosaic.height-1)
                src.top=py;src.bottom=py+1;dest.top=row.toFloat();dest.bottom=row+1f;canvas.drawBitmap(mosaic,src,dest,p)
            }
            val path=Path();route.points.forEachIndexed{i,pt->if(i==0)path.moveTo(v.x(pt),v.y(pt))else path.lineTo(v.x(pt),v.y(pt))}
            p.style=Paint.Style.STROKE;p.strokeJoin=Paint.Join.ROUND;p.strokeCap=Paint.Cap.ROUND;p.strokeWidth=8f;p.color=Color.WHITE;canvas.drawPath(path,p)
            p.strokeWidth=5f;p.color=0xff2563eb.toInt();canvas.drawPath(path,p);p.style=Paint.Style.FILL
            val end=route.points.last();p.color=0xffdc2626.toInt();canvas.drawCircle(v.x(end),v.y(end),6f,p)
            // Bottom edge remains inside the 384x218 H7 image, not the external telemetry bar.
            p.color=Color.WHITE;canvas.drawRect(0f,254f,480f,272f,p);p.color=0xff172638.toInt();p.textSize=12f
            canvas.drawText("© OpenStreetMap contributors | Routing: openrouteservice by HeiGIT",5f,267f,p)
            coroutineContext.ensureActive();token.check()
            return v to MapRenderService.jpeg(out)
        }finally{mosaic.recycle();out.recycle()}
    }
    suspend fun send(context:Context,host:String,view:Viewport,jpg:ByteArray,cancellation:MapIoCancellation):Long =
        MapTransferService(context).send(host,jpg,GeoFrame(view.lat,view.lon,view.latSpan,view.lonSpan),cancellation)
}
