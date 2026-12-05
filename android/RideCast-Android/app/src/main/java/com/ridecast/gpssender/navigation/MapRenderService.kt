package com.ridecast.gpssender.navigation
import android.graphics.Bitmap
import java.io.ByteArrayOutputStream
/** Existing 480x272 bounded JPEG encoder for RCM2. Does not own the bitmap. */
object MapRenderService {
    internal fun jpeg(b: Bitmap): ByteArray {
        require(b.width==MapWire.WIDTH && b.height==MapWire.HEIGHT)
        for(q in listOf(85,70,55,40,25,15,8)) {
            val out=ByteArrayOutputStream()
            check(b.compress(Bitmap.CompressFormat.JPEG,q,out)){"JPEG encoding failed"}
            if(out.size()<=MapWire.MAX_BYTES)return out.toByteArray()
        }
        error("Map cannot fit 48 KiB JPEG limit")
    }
}
class MapStageException(message:String):Exception(message)
