package com.ridecast.gpssender.infotainment

import android.app.Notification
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import android.provider.Telephony
import android.os.Handler
import android.os.Looper

class PhoneNotifications:NotificationListenerService(){
    private var replyKey:String?=null
    private val seen=LinkedHashMap<String,String>()
    override fun onNotificationPosted(s:StatusBarNotification){
        val n=s.notification
        if(n.category==Notification.CATEGORY_CALL && s.packageName==getSystemService(android.telecom.TelecomManager::class.java).defaultDialerPackage){
            val title=n.extras.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
            val person=if(android.os.Build.VERSION.SDK_INT>=31) @Suppress("DEPRECATION") (n.extras.getParcelable(Notification.EXTRA_CALL_PERSON) as? android.app.Person) else null
            Handler(Looper.getMainLooper()).post{PhoneHub.init(this);NativePhone.caller(this,person?.name?.toString()?:title,person?.uri)};return
        }
        if(n.flags and Notification.FLAG_ONGOING_EVENT!=0)return
        if(n.flags and Notification.FLAG_GROUP_SUMMARY!=0)return
        val source=PhoneHub.sourceKey(this,s.packageName);if(s.packageName==packageName)return
        val latest=runCatching { androidx.core.app.NotificationCompat.MessagingStyle.extractMessagingStyleFromNotification(n)?.messages?.lastOrNull() }.getOrNull()
        val title=latest?.person?.name?.toString() ?: n.extras.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val text=latest?.text?.toString()?.takeIf{it.isNotBlank()} ?: n.extras.getCharSequence(Notification.EXTRA_BIG_TEXT)?.toString()?.takeIf{it.isNotBlank()} ?: n.extras.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        if(text.isBlank()||text.contains("you may have new messages",ignoreCase=true)||text.contains("you may have messages",ignoreCase=true))return
        Handler(Looper.getMainLooper()).post{val combined="$title: $text";val fingerprint="${latest?.timestamp ?: 0L}|$combined";if(seen[s.key]==fingerprint)return@post;PhoneHub.init(this);PhoneHub.observeSource(source,s.packageName);if(!PhoneHub.notification(source,combined,n.priority>=Notification.PRIORITY_HIGH))return@post;seen[s.key]=fingerprint;if(seen.size>100)seen.remove(seen.keys.first())
            if(PhoneHub.forwarding.value && source in PhoneHub.sources.value && PhoneHub.ble.state.value=="Connected" && !Regex("(?i)\\b(otp|one.time|verification code|passcode|security code)\\b").containsMatchIn(combined)){
                PhoneHub.clearReply();replyKey=null
                val action=n.actions?.firstOrNull{a->a.remoteInputs?.any{it.allowFreeFormInput}==true}
                val input=action?.remoteInputs?.firstOrNull{it.allowFreeFormInput}
                if(action!=null && input!=null){replyKey=s.key;PhoneHub.offerReply("$source: $title"){message->runCatching{val intent=android.content.Intent();val b=android.os.Bundle();b.putCharSequence(input.resultKey,message);android.app.RemoteInput.addResultsToIntent(arrayOf(input),intent,b);action.actionIntent.send(this,0,intent);true}.getOrDefault(false)}}
            }}
    }
    override fun onListenerConnected(){super.onListenerConnected();Handler(Looper.getMainLooper()).post{PhoneHub.init(this);PhoneHub.listenerConnected.value=true}}
    override fun onListenerDisconnected(){Handler(Looper.getMainLooper()).post{PhoneHub.listenerConnected.value=false;if(replyKey!=null){replyKey=null;PhoneHub.clearReply()}};super.onListenerDisconnected()}
    override fun onNotificationRemoved(s:StatusBarNotification){Handler(Looper.getMainLooper()).post{seen.remove(s.key);if(replyKey==s.key){replyKey=null;PhoneHub.clearReply()}}}
}
