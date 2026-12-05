package com.ridecast.gpssender.navigation.v13

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.AtomicFile
import com.ridecast.gpssender.navigation.MapIoCancellation
import java.io.*
import java.net.URL
import java.net.HttpURLConnection
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock

/** Persistent cache of viewed tiles only. Honor cache expiry and conditional validation. */
object OsmTileCache {
    private const val MAX_BYTES=1024*1024
    private const val WEEK=7L*24*60*60*1000
    private val mutex=Mutex()
    private data class Entry(val expires:Long,val tag:String,val modified:String,val bytes:ByteArray)
    private fun read(file:AtomicFile):Entry?=try {
        DataInputStream(file.openRead()).use{ input ->
            val expiry=input.readLong();val tag=input.readUTF();val modified=input.readUTF();val size=input.readInt()
            require(size in 1..MAX_BYTES);Entry(expiry,tag,modified,ByteArray(size).also{input.readFully(it)})
        }
    }catch(_:Exception){null}
    private fun save(file:AtomicFile,e:Entry){
        val out=file.startWrite();try{val data=DataOutputStream(out);data.writeLong(e.expires);data.writeUTF(e.tag);data.writeUTF(e.modified);data.writeInt(e.bytes.size);data.write(e.bytes);data.flush();file.finishWrite(out)}catch(e:Exception){file.failWrite(out);throw e}
    }
    private fun bitmap(bytes:ByteArray):Bitmap {
        val opts=BitmapFactory.Options().apply{inJustDecodeBounds=true};BitmapFactory.decodeByteArray(bytes,0,bytes.size,opts)
        check(opts.outWidth==256&&opts.outHeight==256){"Invalid OSM tile dimensions"}
        return BitmapFactory.decodeByteArray(bytes,0,bytes.size)?:error("Map tile decode failed")
    }
    private fun expiry(c:HttpURLConnection,now:Long):Long {
        val cc=c.getHeaderField("Cache-Control").orEmpty()
        if(cc.contains("no-cache",true))return now
        val maxAge=Regex("(?:^|,)\\s*max-age\\s*=\\s*(\\d+)",RegexOption.IGNORE_CASE).find(cc)?.groupValues?.get(1)?.toLongOrNull()
        val age=c.getHeaderField("Age")?.toLongOrNull()?.coerceAtLeast(0)?:0L
        if(maxAge!=null)return now+(maxAge-age).coerceIn(0L,365L*86400)*1000
        return c.getHeaderFieldDate("Expires",now+WEEK)
    }
    suspend fun tile(context:Context,z:Int,x:Int,y:Int,token:MapIoCancellation):Bitmap=mutex.withLock {
        token.check();check(!DemoQuota.refresh(context).blocked){DemoQuota.status.value.message}
        val dir=File(context.filesDir,"osm-viewed-tiles-v1");check(dir.isDirectory||dir.mkdirs()){ "Cannot create map cache" }
        val file=AtomicFile(File(dir,"$z-$x-$y.tile"));var cached=read(file);val now=System.currentTimeMillis()
        if(cached!=null&&cached.expires>now){try{return@withLock bitmap(cached.bytes)}catch(_:Exception){file.delete();cached=null}}
        val lease=RouteProvider.connection(context,URL("https://tile.openstreetmap.org/$z/$x/$y.png"));val c=lease.connection
        try{
            token.attach{c.disconnect()};token.check()
            if(cached!=null){if(cached.tag.isNotEmpty())c.setRequestProperty("If-None-Match",cached.tag);if(cached.modified.isNotEmpty())c.setRequestProperty("If-Modified-Since",cached.modified)}
            DemoQuota.reserve(context,2);token.check()
            val code=c.responseCode
            val bytes=if(code==304&&cached!=null)cached.bytes else {RouteProvider.validateStatus(context,code,2);check(c.contentType?.startsWith("image/png",true)==true){"OSM tile was not PNG"};RouteProvider.read(c,MAX_BYTES)}
            token.check();val b=bitmap(bytes)
            try {
                val cc=c.getHeaderField("Cache-Control").orEmpty()
                if(cc.contains("no-store",true))file.delete() else {
                    save(file,Entry(expiry(c,System.currentTimeMillis()),c.getHeaderField("ETag")?:cached?.tag.orEmpty(),c.getHeaderField("Last-Modified")?:cached?.modified.orEmpty(),bytes))
                }
                b
            }catch(e:Exception){b.recycle();throw e}
        }finally{token.detach();lease.close()}
    }
}
