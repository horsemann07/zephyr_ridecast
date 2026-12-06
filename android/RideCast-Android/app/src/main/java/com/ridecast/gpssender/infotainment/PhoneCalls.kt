package com.ridecast.gpssender.infotainment

import android.telecom.Call
import android.telecom.InCallService
import android.app.*
import android.content.Intent
import android.content.BroadcastReceiver
import android.content.Context
import android.os.*
import com.ridecast.gpssender.MainActivity
import com.ridecast.gpssender.R

class PhoneCalls:InCallService(){
    companion object { var current:Call?=null;private set }
    private val calls=mutableListOf<Call>()
    private val cb=object:Call.Callback(){override fun onStateChanged(call:Call,state:Int){refresh()};override fun onDetailsChanged(call:Call,details:Call.Details){refresh()}}
    override fun onCallAdded(call:Call){super.onCallAdded(call);PhoneHub.init(this);calls.add(call);call.registerCallback(cb,Handler(Looper.getMainLooper()));refresh()}
    override fun onCallRemoved(call:Call){if(call.details.disconnectCause.code==android.telecom.DisconnectCause.MISSED)PhoneHub.notification("Phone","Missed call: ${call.details.callerDisplayName?:call.details.handle?.schemeSpecificPart?:"Unknown"}",true);call.unregisterCallback(cb);calls.remove(call);refresh();super.onCallRemoved(call)}
    override fun onDestroy(){calls.forEach{it.unregisterCallback(cb)};calls.clear();refresh();super.onDestroy()}
    private fun refresh(){current=calls.firstOrNull{it.state==Call.STATE_RINGING}?:calls.firstOrNull{it.state!=Call.STATE_DISCONNECTED};PhoneHub.publishCall()
        val nm=getSystemService(NotificationManager::class.java);val c=current;if(c==null){nm.cancel(42);return}
        nm.createNotificationChannel(NotificationChannel("ridecast_calls","Phone calls",NotificationManager.IMPORTANCE_HIGH))
        val p=PendingIntent.getActivity(this,42,Intent(this,MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP).putExtra("openCalls",true),PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
        val builder=Notification.Builder(this,"ridecast_calls").setSmallIcon(R.drawable.ic_stream).setContentTitle(if(c.state==Call.STATE_RINGING)"Incoming phone call" else "Phone call").setContentText("Open RideCast for call controls").setCategory(Notification.CATEGORY_CALL).setOngoing(true).setVisibility(Notification.VISIBILITY_PRIVATE) .setContentIntent(p)
        fun action(code:Int):PendingIntent=PendingIntent.getBroadcast(this,code,Intent(this,CallActionReceiver::class.java).putExtra("action",code).putExtra("token",System.identityHashCode(c)),PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
        if(Build.VERSION.SDK_INT>=31){val person=Person.Builder().setName("Phone call").build();builder.setStyle(if(c.state==Call.STATE_RINGING)Notification.CallStyle.forIncomingCall(person,action(97),action(96)) else Notification.CallStyle.forOngoingCall(person,action(98)))}else if(c.state==Call.STATE_RINGING){builder.addAction(Notification.Action.Builder(android.graphics.drawable.Icon.createWithResource(this,R.drawable.ic_stream),"Accept",action(96)).build());builder.addAction(Notification.Action.Builder(android.graphics.drawable.Icon.createWithResource(this,R.drawable.ic_stream),"Reject",action(97)).build())}else builder.addAction(Notification.Action.Builder(android.graphics.drawable.Icon.createWithResource(this,R.drawable.ic_stream),"End",action(98)).build())
        runCatching{nm.notify(42,builder.build())}
    }
}

class CallActionReceiver:BroadcastReceiver(){override fun onReceive(context:Context,intent:Intent){val c=PhoneCalls.current?:return;if(intent.getIntExtra("token",0)!=System.identityHashCode(c))return;PhoneHub.init(context);PhoneHub.localCall(intent.getIntExtra("action",0))}}
