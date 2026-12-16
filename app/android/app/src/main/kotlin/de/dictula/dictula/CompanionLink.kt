package de.dictula.dictula

import android.bluetooth.le.ScanFilter
import android.companion.AssociationInfo
import android.companion.AssociationRequest
import android.companion.BluetoothLeDeviceFilter
import android.companion.CompanionDeviceManager
import android.companion.ObservingDevicePresenceRequest
import android.content.Context
import android.content.IntentSender
import android.content.pm.PackageManager
import android.os.Build
import androidx.annotation.RequiresApi

/**
 * Zuordnung des gekoppelten Geräts über den CompanionDeviceManager und Beobachtung seiner
 * Anwesenheit (Task_24). Nur ab Android 16 (ObservingDevicePresenceRequest); die Zuordnungs-ID
 * liegt in den SharedPreferences "dictula_wake".
 */
object CompanionLink {
    private const val PREFS = "dictula_wake"
    private const val KEY_ID = "association_id"

    fun isSupported(context: Context): Boolean =
        Build.VERSION.SDK_INT >= 36 &&
            context.packageManager.hasSystemFeature(PackageManager.FEATURE_COMPANION_DEVICE_SETUP)

    private fun cdm(context: Context) = context.getSystemService(CompanionDeviceManager::class.java)

    /** Bestehende Zuordnung zur Adresse (z. B. nach Neuinstallation der Einstellung). */
    @RequiresApi(36)
    fun existing(context: Context, address: String): AssociationInfo? =
        cdm(context).myAssociations.firstOrNull {
            it.deviceMacAddress?.toString().equals(address, ignoreCase = true)
        }

    @RequiresApi(36)
    fun request(address: String): AssociationRequest {
        val filter = BluetoothLeDeviceFilter.Builder()
            .setScanFilter(ScanFilter.Builder().setDeviceAddress(address.uppercase()).build())
            .build()
        return AssociationRequest.Builder().addDeviceFilter(filter).setSingleDevice(true).build()
    }

    @RequiresApi(36)
    fun associate(
        context: Context,
        address: String,
        onPending: (IntentSender) -> Unit,
        onCreated: (AssociationInfo) -> Unit,
        onFailure: () -> Unit,
    ) {
        cdm(context).associate(
            request(address),
            context.mainExecutor,
            object : CompanionDeviceManager.Callback() {
                override fun onAssociationPending(intentSender: IntentSender) = onPending(intentSender)
                override fun onAssociationCreated(associationInfo: AssociationInfo) = onCreated(associationInfo)
                @Deprecated("API 35 ersetzt durch onFailure(Int, CharSequence?)")
                override fun onFailure(error: CharSequence?) = onFailure()
            },
        )
    }

    @RequiresApi(36)
    fun observe(context: Context, id: Int) {
        cdm(context).startObservingDevicePresence(
            ObservingDevicePresenceRequest.Builder().setAssociationId(id).build(),
        )
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putInt(KEY_ID, id).apply()
    }

    fun disable(context: Context) {
        if (Build.VERSION.SDK_INT < 36) return
        val prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val id = prefs.getInt(KEY_ID, -1)
        if (id < 0) return
        val m = cdm(context)
        try {
            m.stopObservingDevicePresence(ObservingDevicePresenceRequest.Builder().setAssociationId(id).build())
        } catch (_: Exception) {
        }
        try {
            m.disassociate(id)
        } catch (_: Exception) {
        }
        prefs.edit().remove(KEY_ID).apply()
    }
}
