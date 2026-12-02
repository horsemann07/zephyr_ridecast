package com.ridecast.gpssender.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.ridecast.gpssender.model.Link
import com.ridecast.gpssender.ui.*
import java.util.Locale
import kotlin.math.*

fun fmt(value: Double?, digits: Int = 1): String = value?.let { String.format(Locale.US,"%.${digits}f",it) } ?: "—"
fun linkColor(link: Link) = when(link) { Link.CONNECTED -> Green; Link.ERROR -> Red; Link.WAITING,Link.CONNECTING,Link.RETRYING -> Amber; Link.IDLE -> Muted }
@Composable fun Tile(modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) {
    Column(modifier.fillMaxWidth().border(1.dp,Outline,RoundedCornerShape(16.dp)).background(Panel,RoundedCornerShape(16.dp)).padding(14.dp),verticalArrangement=Arrangement.spacedBy(9.dp),content=content)
}
@Composable fun Label(text: String) { Text(text,color=Muted,style=MaterialTheme.typography.labelMedium) }
@Composable fun Section(text: String) { Text(text,style=MaterialTheme.typography.titleMedium,fontWeight=FontWeight.SemiBold) }
@Composable fun Status(text: String, color: Color) {
    Surface(color=color.copy(alpha=.12f),shape=RoundedCornerShape(20.dp)) { Text(text,Modifier.padding(horizontal=10.dp,vertical=5.dp),color=color,fontSize=11.sp,fontWeight=FontWeight.SemiBold) }
}
@Composable fun Metric(title: String, value: String, modifier: Modifier = Modifier, color: Color = Color.Unspecified) {
    Tile(modifier) { Label(title); Text(value,color=color,fontWeight=FontWeight.Bold,fontSize=18.sp) }
}
@Composable fun Detail(title: String, value: String, color: Color = Color.Unspecified) {
    Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween,verticalAlignment=Alignment.CenterVertically) { Label(title); Text(value,color=color,fontSize=13.sp,modifier=Modifier.padding(start=12.dp)) }
}
@Composable fun Speedometer(speed: Double?, fresh: Boolean) {
    val value = if(fresh) speed else null
    Box(Modifier.fillMaxWidth().height(245.dp),contentAlignment=Alignment.Center) {
        Canvas(Modifier.fillMaxSize().padding(16.dp)) {
            val radius = min(size.width,size.height)*.43f
            val c = Offset(size.width/2,size.height/2+10.dp.toPx())
            val tl=Offset(c.x-radius,c.y-radius); val arc=Size(radius*2,radius*2)
            drawArc(Outline,135f,270f,false,tl,arc,style=Stroke(11.dp.toPx(),cap=StrokeCap.Round))
            drawArc(brush=Brush.sweepGradient(listOf(Green,Cyan,Color(0xFF147BFF),Green),c),startAngle=135f,sweepAngle=((value ?: 0.0)/140).coerceIn(0.0,1.0).toFloat()*270f,useCenter=false,topLeft=tl,size=arc,style=Stroke(11.dp.toPx(),cap=StrokeCap.Round))
            for(i in 0..28) {
                val a=(135+i*270.0/28)*PI/180
                val r1=radius-18.dp.toPx(); val r2=r1-if(i%4==0) 8.dp.toPx() else 3.dp.toPx()
                drawLine(Muted,Offset(c.x+(cos(a)*r1).toFloat(),c.y+(sin(a)*r1).toFloat()),Offset(c.x+(cos(a)*r2).toFloat(),c.y+(sin(a)*r2).toFloat()),strokeWidth=1.5.dp.toPx())
            }
        }
        Column(horizontalAlignment=Alignment.CenterHorizontally) { Label("LIVE SPEED"); Text(fmt(value,0),fontSize=68.sp,fontWeight=FontWeight.Bold,lineHeight=72.sp); Text("km/h",color=Muted,fontSize=16.sp); Spacer(Modifier.height(8.dp)); Status(if(fresh) "GPS FIX" else "NO LIVE FIX",if(fresh) Green else Amber) }
    }
}
