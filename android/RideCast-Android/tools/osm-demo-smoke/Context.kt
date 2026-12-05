package android.content
class Context {
 val applicationContext get()=this
 private val files=mutableMapOf<String,SharedPreferences>()
 fun getSharedPreferences(name:String,mode:Int)=files.getOrPut(name){SharedPreferences()}
 companion object {const val MODE_PRIVATE=0}
}
class SharedPreferences {
 private val values=mutableMapOf<String,Any?>()
 fun getString(key:String,default:String?):String?=values[key] as? String ?: default
 fun getLong(key:String,default:Long):Long=values[key] as? Long ?: default
 fun edit()=Editor(values)
 class Editor(private val values:MutableMap<String,Any?>){private val pending=mutableMapOf<String,Any?>();fun putString(k:String,v:String?)=apply{pending[k]=v};fun putLong(k:String,v:Long)=apply{pending[k]=v};fun commit():Boolean{values.putAll(pending);return true}}
}
