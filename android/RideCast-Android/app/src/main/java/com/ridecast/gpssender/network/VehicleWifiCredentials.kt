package com.ridecast.gpssender.network

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import org.json.JSONObject
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/** Single last-successful profile. No plaintext password or SSID in preferences. */
internal class VehicleWifiCredentials(context: Context) {
    private val prefs = context.applicationContext.getSharedPreferences("ridecast_local_wifi_v1", Context.MODE_PRIVATE)
    // Deliberately not a data class: its default toString would expose the password.
    class Profile(val ssid: String, val password: String)
    private fun store() = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
    private fun key(create: Boolean): SecretKey {
        val existing = store().getKey(ALIAS, null) as? SecretKey
        if (existing != null) return existing
        check(create) { "Wi-Fi key unavailable" }
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore").apply {
            init(KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256).setRandomizedEncryptionRequired(true).build())
        }.generateKey()
    }
    fun read(): Profile? {
        val encoded = prefs.getString("profile", null) ?: return null
        val bytes = Base64.decode(encoded, Base64.NO_WRAP)
        require(bytes.size > 12 + 16)
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.DECRYPT_MODE, key(false), GCMParameterSpec(128, bytes.copyOfRange(0, 12)))
        cipher.updateAAD(AAD)
        val plain = cipher.doFinal(bytes.copyOfRange(12, bytes.size))
        try {
            val obj = JSONObject(String(plain, Charsets.UTF_8))
            return Profile(obj.getString("ssid"), obj.getString("password"))
        } finally { plain.fill(0) }
    }
    fun save(profile: Profile) {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        cipher.init(Cipher.ENCRYPT_MODE, key(true))
        cipher.updateAAD(AAD)
        val plain = JSONObject().put("ssid", profile.ssid).put("password", profile.password).toString().toByteArray(Charsets.UTF_8)
        try {
            val encrypted = cipher.doFinal(plain)
            require(cipher.iv.size == 12)
            check(prefs.edit().putString("profile", Base64.encodeToString(cipher.iv + encrypted, Base64.NO_WRAP))
                .putBoolean("auto", true).commit()) { "Wi-Fi profile write failed" }
        } finally { plain.fill(0) }
    }
    fun autoEnabled() = prefs.getBoolean("auto", false)
    fun setAuto(enabled: Boolean) = prefs.edit().putBoolean("auto", enabled).commit()
    fun forget(): Boolean {
        val removed = prefs.edit().clear().commit()
        // Deleting the key also invalidates any old copy of the encrypted profile.
        val erased = runCatching { store().deleteEntry(ALIAS) }.isSuccess
        return removed && erased
    }
    companion object {
        private const val ALIAS = "ridecast_local_wifi_aes_v1"
        private val AAD = "RideCast local Wi-Fi profile v1".toByteArray(Charsets.UTF_8)
    }
}
