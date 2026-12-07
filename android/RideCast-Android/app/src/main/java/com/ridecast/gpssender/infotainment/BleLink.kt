package com.ridecast.gpssender.infotainment

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.*
import android.content.Context
import android.os.*
import kotlinx.coroutines.flow.MutableStateFlow
import java.util.UUID

@SuppressLint("MissingPermission")
class BleLink(private val context: Context, private val command: (List<String>)->Unit, private val connected: ()->Unit) {
    companion object {
        val SERVICE: UUID = UUID.fromString("9b050001-731a-4e4a-a38b-50c78e12aa01")
        val RX: UUID = UUID.fromString("9b050002-731a-4e4a-a38b-50c78e12aa01")
        val TX: UUID = UUID.fromString("9b050003-731a-4e4a-a38b-50c78e12aa01")
        val CCC: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
    }
    val state = MutableStateFlow("Disconnected")
    val devices = MutableStateFlow<List<String>>(emptyList())
    val deviceNames=MutableStateFlow<Map<String,String>>(emptyMap())
    val scanActive=MutableStateFlow(false)
    private val handler = Handler(Looper.getMainLooper())
    private val adapter get() = context.getSystemService(BluetoothManager::class.java).adapter
    private var gatt: BluetoothGatt? = null
    private var rx: BluetoothGattCharacteristic? = null
    private var mtu = 23
    var autoReconnect=true
        set(value){field=value;if(!value)handler.removeCallbacks(retry)}
    private var wanted: String? = null
    private var failures=0
    private var scanning = false
    private var busy = false
    private var ready = false
    private val high = ArrayDeque<ByteArray>()
    private val normal = ArrayDeque<ByteArray>()
    private val bulk = ArrayDeque<ByteArray>()
    private val timeout = Runnable { fail("BLE operation timed out") }
    private val retry = Runnable { wanted?.let { open(it) } }
    private val stopScanTask = Runnable { stopScan() }
    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) { handler.post {
            if(scanning){devices.value = (devices.value + result.device.address).distinct();deviceNames.value=deviceNames.value+(result.device.address to (result.scanRecord?.deviceName?:result.device.name?:"RideCast"))}
        } }
        override fun onScanFailed(errorCode: Int) { handler.post { scanning=false;scanActive.value=false; state.value="Scan error $errorCode" } }
    }
    fun scan() { stopScan(); devices.value=emptyList(); try {
        val scanner=adapter?.bluetoothLeScanner ?: error("Enable Bluetooth")
        scanning=true;scanActive.value=true; scanner.startScan(listOf(ScanFilter.Builder().setServiceUuid(ParcelUuid(SERVICE)).build()), ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(),scanCallback)
        handler.postDelayed(stopScanTask,10000)
    } catch(e:Exception) { scanning=false;scanActive.value=false; state.value="Scan unavailable: ${e.javaClass.simpleName}" } }
    private fun stopScan() { handler.removeCallbacks(stopScanTask); if(scanning) runCatching { adapter?.bluetoothLeScanner?.stopScan(scanCallback) }; scanning=false;scanActive.value=false }
    fun connect(address:String) { if(wanted==address&&gatt!=null)return;stop(); failures=0;wanted=address;state.value="Connecting $address"; handler.postDelayed(retry,500) }
    private fun open(address:String) { if(wanted!=address||gatt!=null) return; try {
        val dev=adapter?.getRemoteDevice(address) ?: error("Bluetooth unavailable")
        state.value="Connecting $address"; gatt=dev.connectGatt(context,false,callback,BluetoothDevice.TRANSPORT_LE)
        check(gatt!=null); arm()
    } catch(e:Exception) { fail("Connection unavailable") } }
    fun stop() { wanted=null; handler.removeCallbacks(retry); stopScan(); close(); state.value="Disconnected" }
    private fun close() { handler.removeCallbacks(timeout); val old=gatt; gatt=null; ready=false; busy=false; rx=null; mtu=23; high.clear(); normal.clear();bulk.clear(); runCatching { old?.disconnect() }; runCatching { old?.close() } }
    private fun fail(reason:String) { close(); state.value=reason; handler.removeCallbacks(retry); if(wanted!=null&&autoReconnect&&++failures<=5) handler.postDelayed(retry,(3000L*failures).coerceAtMost(15000L)) else if(wanted!=null)state.value="$reason; select device to retry" }
    private fun arm() { handler.removeCallbacks(timeout); handler.postDelayed(timeout,60000) }
    private fun done() { handler.removeCallbacks(timeout) }
    private fun on(g:BluetoothGatt, block:()->Unit) { handler.post { if(gatt===g) try { block() } catch(e:Exception) { fail("BLE ${e.javaClass.simpleName}") } } }
    private val callback=object:BluetoothGattCallback() {
        override fun onConnectionStateChange(g:BluetoothGatt,status:Int,newState:Int)=on(g) {
            if(status!=BluetoothGatt.GATT_SUCCESS || newState==BluetoothProfile.STATE_DISCONNECTED) fail("Disconnected; retrying")
            else if(newState==BluetoothProfile.STATE_CONNECTED) { check(g.requestMtu(247)); arm() }
        }
        override fun onMtuChanged(g:BluetoothGatt,m:Int,status:Int)=on(g) {
            check(status==BluetoothGatt.GATT_SUCCESS && m>=InfoWire.MTU); mtu=m; check(g.discoverServices());arm()
        }
        override fun onServicesDiscovered(g:BluetoothGatt,status:Int)=on(g) {
            check(status==BluetoothGatt.GATT_SUCCESS)
            val svc=g.getService(SERVICE) ?: error("Wrong device")
            rx=svc.getCharacteristic(RX) ?: error("Missing RX")
            val tx=svc.getCharacteristic(TX) ?: error("Missing TX")
            check(g.setCharacteristicNotification(tx,true)); val d=tx.getDescriptor(CCC) ?: error("Missing CCC")
            // Encrypted CCC triggers platform bonding when needed.
            if(Build.VERSION.SDK_INT>=33) check(g.writeDescriptor(d,BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)==BluetoothStatusCodes.SUCCESS)
            else { @Suppress("DEPRECATION") d.value=BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE; @Suppress("DEPRECATION") check(g.writeDescriptor(d)) }
            arm()
        }
        override fun onDescriptorWrite(g:BluetoothGatt,d:BluetoothGattDescriptor,status:Int)=on(g) {
            if(status!=BluetoothGatt.GATT_SUCCESS||d.uuid!=CCC){fail("Subscription failed ($status); check bond on both devices");return@on}; done(); failures=0;ready=true; state.value="Connected"; connected(); pump()
        }
        override fun onCharacteristicWrite(g:BluetoothGatt,c:BluetoothGattCharacteristic,status:Int)=on(g) {
            check(c.uuid==RX && status==BluetoothGatt.GATT_SUCCESS); done();busy=false;pump()
        }
        override fun onCharacteristicChanged(g:BluetoothGatt,c:BluetoothGattCharacteristic,value:ByteArray) { val copy=value.copyOf(); on(g){if(ready && c.uuid==TX) InfoWire.parse(copy)?.let(command)} }
        @Deprecated("Legacy callback") override fun onCharacteristicChanged(g:BluetoothGatt,c:BluetoothGattCharacteristic) { onCharacteristicChanged(g,c,c.value ?: return) }
    }
    fun send(bytes:ByteArray,urgent:Boolean=false):Boolean {
        if(!ready || bytes.size>mtu-3 || InfoWire.parse(bytes)==null) return false
        val q=if(urgent) high else normal
        if(q.size>=32) return false
        q.addLast(bytes); pump(); return true
    }
    fun sendBulk(bytes:ByteArray):Boolean {if(!ready||bytes.size>mtu-3||bulk.size>=2||InfoWire.parse(bytes)==null)return false;bulk.addLast(bytes);pump();return true}
    fun clearBulk(){bulk.clear()}
    private fun pump() { if(!ready || busy) return; val g=gatt?:return; val c=rx?:return
        val b=high.removeFirstOrNull() ?: normal.removeFirstOrNull() ?: bulk.removeFirstOrNull() ?: return
        try { busy=true; if(Build.VERSION.SDK_INT>=33) check(g.writeCharacteristic(c,b,BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)==BluetoothStatusCodes.SUCCESS)
            else { @Suppress("DEPRECATION") c.value=b; c.writeType=BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT; @Suppress("DEPRECATION") check(g.writeCharacteristic(c)) }; arm()
        } catch(e:Exception) { fail("GATT write failed") }
    }
}
