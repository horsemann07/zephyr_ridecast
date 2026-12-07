package com.ridecast.gpssender.infotainment

import android.annotation.SuppressLint
import android.content.Context
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.content.ComponentName
import android.net.Uri
import android.os.*
import android.telecom.TelecomManager
import android.telephony.PhoneNumberUtils
import kotlinx.coroutines.flow.MutableStateFlow
import org.json.JSONArray
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.*

object PhoneHub {
    data class Favorite(val name:String,val number:String)
    lateinit var context:Context; private set
    lateinit var ble:BleLink; private set
    val favorites=MutableStateFlow<List<Favorite>>(emptyList())
    val status=MutableStateFlow("Not connected")
    val media=MutableStateFlow("No media session")
    val alerts=MutableStateFlow<List<String>>(emptyList())
    val listenerConnected=MutableStateFlow(false)
    val notificationStatus=MutableStateFlow("No new notification queued")
    val forwarding=MutableStateFlow(false)
    val sources=MutableStateFlow(setOf("WhatsApp","Gmail","Phone"))
    val observedSources=MutableStateFlow<Map<String,String>>(emptyMap())
    fun sourceKey(c:Context,pkg:String):String=when(pkg){"com.whatsapp","com.whatsapp.w4b"->"WhatsApp";"org.telegram.messenger"->"Telegram";"com.google.android.gm"->"Gmail";c.getSystemService(TelecomManager::class.java).defaultDialerPackage->"Phone";android.provider.Telephony.Sms.getDefaultSmsPackage(c)->"SMS";else->pkg}
    fun observeSource(key:String,pkg:String){if(key !in observedSources.value){val label=runCatching{context.packageManager.getApplicationLabel(context.packageManager.getApplicationInfo(pkg,0)).toString()}.getOrDefault(pkg);observedSources.value=observedSources.value+(key to label)}}
    fun installedSources():Map<String,String>{val pm=context.packageManager;val intent=android.content.Intent(android.content.Intent.ACTION_MAIN).addCategory(android.content.Intent.CATEGORY_LAUNCHER);return (mapOf("WhatsApp" to "WhatsApp","Gmail" to "Gmail","Phone" to "Phone")+pm.queryIntentActivities(intent,0).filter{it.activityInfo.packageName!=context.packageName}.associate{sourceKey(context,it.activityInfo.packageName) to it.loadLabel(pm).toString()}+observedSources.value).toSortedMap()}
    fun setSource(name:String,enabled:Boolean){if(!enabled)clearReply();sources.value=if(enabled)sources.value+name else sources.value-name;prefs.edit().putStringSet("sources",sources.value).apply()}

    val call=MutableStateFlow("Idle")
    data class DisplayPrefs(val policy:Int=0,val popups:Boolean=true,val dark:Boolean=false,val debug:Boolean=false)
    val display=MutableStateFlow(DisplayPrefs())
    val dialRequest=MutableStateFlow<String?>(null)
    private var lastSettingsAt=0L
    val autoBle=MutableStateFlow(true)
    fun setAutoBle(v:Boolean){autoBle.value=v;ble.autoReconnect=v;prefs.edit().putBoolean("autoBle",v).apply()}
    val audioDevice=MutableStateFlow("No Bluetooth audio device")
    val mediaActions=MutableStateFlow(0L)
    val mediaPlaying=MutableStateFlow(false)
    val mediaPosition=MutableStateFlow(0L)
    val mediaDuration=MutableStateFlow(0L)
    val replies=MutableStateFlow(listOf("I am riding, call later", "I will reply shortly", "On my way"))
    private var replyTarget=0
    private var replySender: ((String)->Boolean)?=null
    private var replyCounter=0
    fun clearReply(){replyTarget=0;replySender=null;if(running)send(true,"REPLY","0")}
    fun offerReply(label:String,sender:(String)->Boolean){if(!running||!forwarding.value||ble.state.value!="Connected")return;replyCounter=if(replyCounter==65535)1 else replyCounter+1;replyTarget=replyCounter;replySender=sender;if(!send(true,"REPLY",replyTarget.toString(),InfoWire.field(label,65)))clearReply()}
    fun setReply(i:Int,text:String){if(i !in 0..2)return;clearReply();val r=replies.value.toMutableList();r[i]=InfoWire.field(text,32);replies.value=r;prefs.edit().putString("reply$i",r[i]).apply();publishReplies()}
    private fun publishReplies(){if(running)replies.value.forEachIndexed{i,t->send(false,"PRESET",i.toString(),InfoWire.field(t,32))}}

    private var artworkRevision=1
    private var artworkKey=""
    private var artwork:ByteArray?=null
    private var artworkOffset=-1
    private var artworkAt=0L
    private var artworkCrc=0L
    private val artTick=object:Runnable{override fun run(){if(!running)return;transferArtwork();handler.postDelayed(this,75)}}
    private fun prepareArtwork(m:android.media.MediaMetadata?,key:String){
        if(key==artworkKey)return;artworkKey=key;artworkRevision=if(artworkRevision==65535)1 else artworkRevision+1;ble.clearBulk();artworkOffset=-1;artworkAt=0
        artwork=runCatching{val b=m?.getBitmap(android.media.MediaMetadata.METADATA_KEY_ART)?:m?.getBitmap(android.media.MediaMetadata.METADATA_KEY_ALBUM_ART)?:m?.getBitmap(android.media.MediaMetadata.METADATA_KEY_DISPLAY_ICON)?:return@runCatching null
            val small=android.graphics.Bitmap.createScaledBitmap(b,40,40,true);val p=IntArray(1600);small.getPixels(p,0,40,0,0,40,40);val bytes=ByteArray(3200);p.forEachIndexed{i,v->val rgb=((v shr 8) and 0xf800) or ((v shr 5) and 0x07e0) or ((v shr 3) and 31);bytes[i*2]=rgb.toByte();bytes[i*2+1]=(rgb shr 8).toByte()};bytes}.getOrNull()
        artworkCrc=artwork?.let{java.util.zip.CRC32().apply{update(it)}.value}?:0L
    }
    private fun transferArtwork(){
        if(ble.state.value!="Connected")return;val a=artwork?:return;val now=SystemClock.elapsedRealtime();val rev=artworkRevision.toString()
        if(artworkOffset<0){if(artworkAt!=0L&&now-artworkAt<60000)return;if(ble.sendBulk(InfoWire.encode("ARTBEGIN",rev,artworkCrc.toString())))artworkOffset=0;return}
        if(artworkOffset==a.size){if(ble.sendBulk(InfoWire.encode("ARTEND",rev))){artworkOffset=-1;artworkAt=now};return}
        val end=(artworkOffset+50).coerceAtMost(a.size);val chars="0123456789abcdef";val hex=buildString{for(i in artworkOffset until end){val x=a[i].toInt() and 255;append(chars[x shr 4]);append(chars[x and 15])}}
        if(ble.sendBulk(InfoWire.encode("ART",rev,artworkOffset.toString(),hex)))artworkOffset=end
    }

    fun settings(v:DisplayPrefs){display.value=v;prefs.edit().putInt("policy",v.policy).putBoolean("popups",v.popups).putBoolean("dark",v.dark).putBoolean("debug",v.debug).apply();publishSettings()}
    private fun publishSettings(){if(!running)return;val v=display.value;if(send(false,"SET",v.policy.toString(),if(v.popups)"1" else "0",if(v.dark)"1" else "0",if(v.debug)"1" else "0"))lastSettingsAt=SystemClock.elapsedRealtime()}

    private val handler=Handler(Looper.getMainLooper())
    private var running=false
    private var lastSmsCap="";private var lastSmsCapAt=0L
    private var lastMedia=""; private var lastCall=""
    private var syncPending=false; private var revision=1; private var confirmedRevision=0; private var syncAt=0L; private var lastCallAt=0L; private var lastMediaAt=0L
    private val recentCommands=LinkedHashMap<String,Boolean>()
    private val prefs get()=context.getSharedPreferences("ridecast_infotainment",Context.MODE_PRIVATE)
    fun init(c:Context) { if(::context.isInitialized) return; context=c.applicationContext
        ble=BleLink(context,::command) { lastMedia="";lastCall="";lastSmsCap="";recentCommands.clear();confirmedRevision=0;syncPending=true;syncAt=0;lastSettingsAt=0;clearReply();publishReplies();artworkOffset=-1;artworkAt=0;snapshot() }
        autoBle.value=prefs.getBoolean("autoBle",true);ble.autoReconnect=autoBle.value
        replies.value=replies.value.mapIndexed{i,t->prefs.getString("reply$i",t)?:t}
        forwarding.value=prefs.getBoolean("forward",false)
        sources.value=prefs.getStringSet("sources",setOf("WhatsApp","Gmail","Phone"))?.toSet()?:emptySet()
        display.value=DisplayPrefs(prefs.getInt("policy",0).coerceIn(0,3),prefs.getBoolean("popups",true),prefs.getBoolean("dark",false),prefs.getBoolean("debug",false))
        runCatching { val a=JSONArray(prefs.getString("favorites","[]"));favorites.value=(0 until a.length()).map { val o=a.getJSONObject(it);Favorite(o.getString("name"),o.getString("number")) }.take(10) }
    }
    fun setForward(v:Boolean) { forwarding.value=v;if(!v)clearReply();prefs.edit().putBoolean("forward",v).apply() }
    fun add(name:String,number:String) { val n=PhoneNumberUtils.normalizeNumber(number);if(!n.matches(Regex("\\+?[0-9]{3,20}")) || favorites.value.size>=10 || favorites.value.any{it.number==n}) return; save(favorites.value+Favorite(name.take(80),n)) }
    fun remove(i:Int){save(favorites.value.filterIndexed { index,_->index!=i })}
    fun move(i:Int,d:Int) { val j=i+d; if(j !in favorites.value.indices) return; val f=favorites.value.toMutableList();val a=f[i];f[i]=f[j];f[j]=a;save(f) }
    private fun save(f:List<Favorite>) { favorites.value=f; val a=JSONArray();f.forEach{a.put(JSONObject().put("name",it.name).put("number",it.number))};prefs.edit().putString("favorites",a.toString()).apply();revision=if(revision==65535)1 else revision+1; confirmedRevision=0;syncPending=true;syncAt=0 }
    fun sync(){confirmedRevision=0;syncPending=true;syncAt=0;snapshot()}
    fun start(c:Context){init(c); if(running)return; running=true; NativePhone.start(context); handler.post(tick);handler.post(artTick);if(autoBle.value)prefs.getString("device",null)?.let{ble.connect(it)} }
    fun connect(address:String){prefs.edit().putString("device",address).apply();ble.connect(address)}
    fun stop(){if(!::context.isInitialized)return; running=false; mediaActions.value=0;media.value="No active RideCast session"; NativePhone.stop(context); clearReply(); handler.removeCallbacks(tick);handler.removeCallbacks(artTick);ble.stop();lastMedia="";lastCall="";status.value="Disconnected"}
    fun disconnect(){ble.stop()}
    fun forget(){clearReply();ble.stop();prefs.edit().remove("device").apply()}
    private val tick=object:Runnable { override fun run(){if(!running)return;snapshot();handler.postDelayed(this,2000)} }
    private fun send(urgent:Boolean,vararg f:String)=ble.send(InfoWire.encode(*f),urgent)
    private fun controller():MediaController?=runCatching { context.getSystemService(MediaSessionManager::class.java).getActiveSessions(ComponentName(context,PhoneNotifications::class.java)).let { sessions->sessions.firstOrNull{it.playbackState?.state==PlaybackState.STATE_PLAYING}?:sessions.firstOrNull() } }.getOrNull()
    private fun snapshot(){ if(!running)return
        NativePhone.refresh(context)
        val audio=runCatching { context.getSystemService(android.media.AudioManager::class.java).getDevices(android.media.AudioManager.GET_DEVICES_OUTPUTS).firstOrNull{it.type in listOf(android.media.AudioDeviceInfo.TYPE_BLUETOOTH_A2DP,android.media.AudioDeviceInfo.TYPE_BLUETOOTH_SCO,26,27)} }.getOrNull()
        audioDevice.value=audio?.productName?.toString()?:"No Bluetooth audio device"
        val controllerNow=controller();val playback=controllerNow?.playbackState
        mediaActions.value=playback?.actions?:0L;mediaPlaying.value=playback?.state==PlaybackState.STATE_PLAYING
        media.value=(controllerNow?.metadata?.getString(android.media.MediaMetadata.METADATA_KEY_TITLE)?:"No media session")+" — "+(controllerNow?.metadata?.getString(android.media.MediaMetadata.METADATA_KEY_ARTIST)?:"")
        mediaPosition.value=position(playback);mediaDuration.value=controllerNow?.metadata?.getLong(android.media.MediaMetadata.METADATA_KEY_DURATION)?.coerceAtLeast(0)?:0L
        if(ble.state.value!="Connected")return
        send(false,"AUDIO",InfoWire.field(audioDevice.value,48));publishVolume()
        val battery=context.getSystemService(BatteryManager::class.java).getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY).takeIf{it in 0..100}?:-1
        val charging=context.registerReceiver(null,android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED))?.getIntExtra(BatteryManager.EXTRA_PLUGGED,0)?.let{it!=0}?:false
        val headset=audio!=null
        send(true,"SYS",battery.toString(),SimpleDateFormat("hh:mm",Locale.US).format(Date()),if(charging)"1" else "0",if(headset)"1" else "0")
        if(SystemClock.elapsedRealtime()-lastSettingsAt>5000)publishSettings()
        val c=controller();val m=c?.metadata;val p=c?.playbackState
        val title=InfoWire.field(m?.getString(android.media.MediaMetadata.METADATA_KEY_TITLE)?:"No media session",40)
        val artist=InfoWire.field(m?.getString(android.media.MediaMetadata.METADATA_KEY_ARTIST)?:"",32)
        prepareArtwork(m,"${c?.packageName}|${m?.getString(android.media.MediaMetadata.METADATA_KEY_MEDIA_ID)}|$title|$artist")
        val dur=(m?.getLong(android.media.MediaMetadata.METADATA_KEY_DURATION)?:0L).coerceIn(0,86400000)/1000
        val pos=position(p).coerceIn(0,86400000)/1000
        val fields=arrayOf("MEDIA",if(p?.state==PlaybackState.STATE_PLAYING)"1" else "0",title,artist,pos.toString(),dur.toString(),(p?.actions?:0L).toString(),artworkRevision.toString())
        media.value="$title — $artist"; val encoded=fields.joinToString("|");if((encoded!=lastMedia || SystemClock.elapsedRealtime()-lastMediaAt>5000) && send(false,*fields)){lastMedia=encoded;lastMediaAt=SystemClock.elapsedRealtime()}
        publishCall()
        if((syncPending && (syncAt==0L || SystemClock.elapsedRealtime()-syncAt>=4000))||SystemClock.elapsedRealtime()-syncAt>30000){
            val f=favorites.value;val rev=revision.toString();confirmedRevision=0;syncPending=true;syncAt=SystemClock.elapsedRealtime();var ok=send(false,"FBEGIN",rev,f.size.toString()); f.forEachIndexed{i,x->if(ok)ok=send(false,"FAV",rev,i.toString(),InfoWire.field(x.name,48),x.number)};if(ok)send(false,"FEND",rev)
        }
    }
    fun publishCall(){ if(!::context.isInitialized)return
        val state=NativePhone.state; val name=InfoWire.field(NativePhone.name,70);val token=NativePhone.token
        call.value=if(state==0)"Idle" else if(state==1)"Incoming: $name" else "Call: $name"
        val wire="$state|$name|$token";if(running && (wire!=lastCall || SystemClock.elapsedRealtime()-lastCallAt>4000) && send(true,"CALL",state.toString(),name,token.toString())){lastCall=wire;lastCallAt=SystemClock.elapsedRealtime()}
        if(running){send(false,"CAP",if(NativePhone.canControl(context))"1" else "0",if(androidx.core.content.ContextCompat.checkSelfPermission(context,android.Manifest.permission.CALL_PHONE)==android.content.pm.PackageManager.PERMISSION_GRANTED)"1" else "0");val cap=if(NativePhone.canReply(context))"1" else "0";val now=SystemClock.elapsedRealtime();if((cap!=lastSmsCap||now-lastSmsCapAt>5000)&&send(true,"SMSCAP",cap)){lastSmsCap=cap;lastSmsCapAt=now}}
    }
    private fun position(p:PlaybackState?):Long {if(p==null)return 0;return (p.position+if(p.state==PlaybackState.STATE_PLAYING && p.lastPositionUpdateTime>0)((SystemClock.elapsedRealtime()-p.lastPositionUpdateTime).coerceAtLeast(0)*p.playbackSpeed).toLong() else 0).coerceAtLeast(0)}
    fun notification(source:String,text:String,priority:Boolean):Boolean {
        if(!::context.isInitialized || !running || !forwarding.value || source !in sources.value || ble.state.value!="Connected")return false
        if(Regex("(?i)\\b(otp|one.time|verification code|passcode|security code)\\b").containsMatchIn(text))return false
        val s=InfoWire.field(observedSources.value[source]?:source,15);val t=InfoWire.field(text,80)
        val sent=send(true,"ALERT",if(priority)"1" else "0",s,t)
        if(sent){alerts.value=(listOf("$s: $t")+alerts.value).take(30);notificationStatus.value="Latest alert queued for H7: $s"}
        else notificationStatus.value="Alert queue busy; notification not forwarded"
        return sent
    }
    fun isDialer()=context.getSystemService(TelecomManager::class.java).defaultDialerPackage==context.packageName
    @SuppressLint("MissingPermission") fun dial(number:String):Boolean = runCatching { check(androidx.core.content.ContextCompat.checkSelfPermission(context,android.Manifest.permission.CALL_PHONE)==android.content.pm.PackageManager.PERMISSION_GRANTED);check(number.matches(Regex("\\+?[0-9]{3,20}"))); context.getSystemService(TelecomManager::class.java).placeCall(Uri.fromParts("tel",number,null),Bundle());true }.getOrDefault(false)
    fun smsResult(token:Int,result:String){send(true,"SMSRES",token.toString(),InfoWire.field(result,38))}
    fun localCall(action:Int):Boolean=NativePhone.action(context,action)
    private fun publishVolume(){val a=context.getSystemService(android.media.AudioManager::class.java);val max=a.getStreamMaxVolume(android.media.AudioManager.STREAM_MUSIC);val v=a.getStreamVolume(android.media.AudioManager.STREAM_MUSIC);send(false,"VOL",(if(max>0)v*100/max else 0).toString())}
    private fun volumeAction(action:Int):Boolean=runCatching{val a=context.getSystemService(android.media.AudioManager::class.java);check(!a.isVolumeFixed);a.adjustStreamVolume(android.media.AudioManager.STREAM_MUSIC,if(action==145)android.media.AudioManager.ADJUST_RAISE else android.media.AudioManager.ADJUST_LOWER,0);publishVolume();true}.getOrDefault(false)
    fun mediaAction(action:Int):Boolean=runCatching{val c=controller()?:error("No media");val p=c.playbackState?:error("No state");val t=c.transportControls;val a=p.actions
        when(action){99->{val isPlaying=p.state==PlaybackState.STATE_PLAYING;val direct=if(isPlaying)PlaybackState.ACTION_PAUSE else PlaybackState.ACTION_PLAY;if(a and direct!=0L){if(isPlaying)t.pause()else t.play()}else{check(a and PlaybackState.ACTION_PLAY_PAUSE!=0L);val code=android.view.KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE;check(c.dispatchMediaButtonEvent(android.view.KeyEvent(android.view.KeyEvent.ACTION_DOWN,code)));c.dispatchMediaButtonEvent(android.view.KeyEvent(android.view.KeyEvent.ACTION_UP,code))}};100->{check(a and PlaybackState.ACTION_SKIP_TO_PREVIOUS!=0L);t.skipToPrevious()};101->{check(a and PlaybackState.ACTION_SKIP_TO_NEXT!=0L);t.skipToNext()};102,103->{if(a and PlaybackState.ACTION_SEEK_TO!=0L)t.seekTo((position(p)+if(action==102)-10000 else 10000).coerceIn(0,mediaDuration.value.takeIf{it>0}?:Long.MAX_VALUE))else if(action==102 && a and PlaybackState.ACTION_REWIND!=0L)t.rewind()else if(action==103 && a and PlaybackState.ACTION_FAST_FORWARD!=0L)t.fastForward()else error("Seek unavailable")};else->error("Unsupported")};true}.getOrDefault(false)
    private fun command(f:List<String>){if(!running || f.size!=3 || f[0]!="CMD")return;val id=f[1].toIntOrNull()?.takeIf{it in 1..65535}?:return;val action=f[2].toIntOrNull()?:return;if(action==105){if(id==revision){confirmedRevision=id;syncPending=false;status.value="Favorites confirmed by H7"};return};val key="$id:$action";val result=recentCommands[key]?:when(action){in 96..98->NativePhone.action(context,action,id);in 99..103->mediaAction(action);in 141..143->NativePhone.rejectWithSms(context,id,replies.value[action-141]);144,145->volumeAction(action);in 138..140->if(forwarding.value && id==replyTarget && replyTarget!=0){val ok=replySender?.invoke(replies.value[action-138])==true;if(ok)clearReply();ok}else false;104->{alerts.value=emptyList();clearReply();true};in 128..131->{settings(display.value.copy(policy=action-128));true};132,133->{settings(display.value.copy(popups=action==133));true};134,135->{settings(display.value.copy(dark=action==135));true};136,137->{settings(display.value.copy(debug=action==137));true};in 112..121->if(confirmedRevision==revision && !syncPending) favorites.value.getOrNull(action-112)?.let{dial(it.number)}?:false else false;else->false}.also{recentCommands[key]=it;if(recentCommands.size>64)recentCommands.remove(recentCommands.keys.first())};send(true,"ACK",id.toString(),if(result)"1" else "0");status.value=if(result)"Command submitted" else "Command unavailable";publishCall() }
}
