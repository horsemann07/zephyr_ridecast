package com.ridecast.gpssender.infotainment

import android.Manifest
import android.annotation.SuppressLint
import android.content.*
import android.content.pm.PackageManager
import android.os.Build
import android.telecom.TelecomManager
import android.telephony.TelephonyManager
import androidx.core.content.ContextCompat

/** Native cellular phone remains default. Call state is authoritative; commands are best effort. */
object NativePhone {
    var state=0; private set
    var name="Unknown caller"; private set
    var number=""; private set
    private var smsNumberVerified=false
    var token=1; private set
    private var receiver: BroadcastReceiver?=null
    private fun has(c:Context,p:String)=ContextCompat.checkSelfPermission(c,p)==PackageManager.PERMISSION_GRANTED
    fun canControl(c:Context)=has(c,Manifest.permission.READ_PHONE_STATE)&&has(c,Manifest.permission.ANSWER_PHONE_CALLS)
    private fun update(s:Int){
        if(s==state)return
        if(s==1 || state==0){token=if(token==65535)1 else token+1;name="Unknown caller";number="";smsNumberVerified=false}
        state=s;if(s==0){name="Unknown caller";number="";smsNumberVerified=false}
        PhoneHub.publishCall()
    }
    @SuppressLint("MissingPermission") @Suppress("DEPRECATION")
    fun refresh(c:Context){if(!has(c,Manifest.permission.READ_PHONE_STATE)) {update(0);return}
        runCatching{val t=c.getSystemService(TelephonyManager::class.java); update(when(t.callState){TelephonyManager.CALL_STATE_RINGING->1;TelephonyManager.CALL_STATE_OFFHOOK->2;else->0})}}
    fun start(c:Context){if(receiver!=null)return
        val r=object:BroadcastReceiver(){override fun onReceive(context:Context,intent:Intent){if(intent.action!=TelephonyManager.ACTION_PHONE_STATE_CHANGED)return;refresh(context);if(state==1 && intent.getStringExtra(TelephonyManager.EXTRA_STATE)==TelephonyManager.EXTRA_STATE_RINGING){ @Suppress("DEPRECATION") val incoming=intent.getStringExtra(TelephonyManager.EXTRA_INCOMING_NUMBER); if(!incoming.isNullOrBlank()) identify(context,incoming,true) }}}
        try {ContextCompat.registerReceiver(c,r,IntentFilter(TelephonyManager.ACTION_PHONE_STATE_CHANGED),ContextCompat.RECEIVER_EXPORTED);receiver=r;refresh(c)}catch(_:Exception){}
    }
    fun stop(c:Context){receiver?.let{runCatching{c.unregisterReceiver(it)}};receiver=null;state=0;name="Unknown caller";number="";smsNumberVerified=false}
    private fun identify(c:Context, raw:String, verified:Boolean=false) {
        val n=android.telephony.PhoneNumberUtils.normalizeNumber(raw)
        if(!n.matches(Regex("\\+?[0-9]{3,20}")))return
        if(smsNumberVerified && !verified && number!=n)return
        number=n; if(verified)smsNumberVerified=true
        val uri=android.net.Uri.withAppendedPath(android.provider.ContactsContract.PhoneLookup.CONTENT_FILTER_URI,android.net.Uri.encode(n))
        val resolved=runCatching { c.contentResolver.query(uri,arrayOf(android.provider.ContactsContract.PhoneLookup.DISPLAY_NAME),null,null,null)?.use{if(it.moveToFirst())it.getString(0) else null} }.getOrNull()
        name=resolved?.takeIf{it.isNotBlank()}?:PhoneHub.favorites.value.firstOrNull{android.telephony.PhoneNumberUtils.compare(it.number,n)}?.name?:n
        PhoneHub.publishCall()
    }
    fun caller(c:Context,label:String,uri:String?=null){refresh(c);if(state!=1)return
        if(uri?.startsWith("tel:")==true)identify(c,uri.removePrefix("tel:"))
        else if(label.matches(Regex("[+0-9 ()-]{3,25}")))identify(c,label)
        else if(number.isBlank()&&label.isNotBlank()&&label.lowercase() !in setOf("incoming call","phone call","unknown","unknown caller","phone")){name=label;PhoneHub.publishCall()}
    }
    fun canReply(c:Context)=state==1&&smsNumberVerified&&canControl(c)&&has(c,Manifest.permission.SEND_SMS)&&number.matches(Regex("\\+?[0-9]{3,20}"))
    @SuppressLint("MissingPermission") @Suppress("DEPRECATION")
    fun rejectWithSms(c:Context,expectedToken:Int,message:String):Boolean {
        refresh(c);if(token!=expectedToken||state!=1||!canReply(c)||message.isBlank())return false
        val destination=number
        if(!action(c,97,expectedToken)){PhoneHub.smsResult(expectedToken,"Reject failed; no SMS");return false}
        val ok=runCatching { android.telephony.SmsManager.getDefault().sendTextMessage(destination,null,message,null,null);true }.getOrDefault(false)
        PhoneHub.smsResult(expectedToken,if(ok)"Reject + SMS submitted" else "Reject submitted; SMS failed")
        return ok
    }
    @SuppressLint("MissingPermission") @Suppress("DEPRECATION")
    fun action(c:Context,action:Int,expectedToken:Int=token):Boolean=runCatching{
        check(canControl(c));refresh(c);check(token==expectedToken);val t=c.getSystemService(TelecomManager::class.java)
        when(action){96->{check(state==1);t.acceptRingingCall();true};97->{check(state==1);t.endCall()};98->{check(state==2);t.endCall()};else->false}
    }.getOrDefault(false)
}
