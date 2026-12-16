package de.dictula.dictula

import android.content.Context
import android.content.Intent
import android.content.IntentSender
import android.os.Bundle
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine

/**
 * Oberfläche auf der gemeinsamen Engine (Task_24, EngineHolder); nimmt den Systemdialog für die
 * Zuordnung des Geräts entgegen (CompanionDeviceManager).
 */
class MainActivity : FlutterActivity() {
    private var pendingAssociate: ((String) -> Unit)? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        EngineHolder.activity = this
        super.onCreate(savedInstanceState)
    }

    override fun provideFlutterEngine(context: Context): FlutterEngine = EngineHolder.ensure(context)

    override fun shouldDestroyEngineWithHost(): Boolean = false

    override fun onDestroy() {
        super.onDestroy()
        EngineHolder.activityGone(this)
    }

    /** Gerät zuordnen und beobachten; Ergebnis "ok", "rejected", "notFound" oder "unsupported". */
    fun associate(address: String, done: (String) -> Unit) {
        if (!CompanionLink.isSupported(this)) return done("unsupported")
        val existing = CompanionLink.existing(this, address)
        if (existing != null) {
            CompanionLink.observe(this, existing.id)
            return done("ok")
        }
        pendingAssociate?.invoke("rejected")
        pendingAssociate = done
        CompanionLink.associate(
            this,
            address,
            onPending = { sender ->
                try {
                    startIntentSenderForResult(sender, REQUEST_ASSOCIATE, null, 0, 0, 0)
                } catch (e: IntentSender.SendIntentException) {
                    finishAssociate("rejected")
                }
            },
            onCreated = { info ->
                try {
                    CompanionLink.observe(this, info.id)
                    finishAssociate("ok")
                } catch (e: Exception) {
                    finishAssociate("rejected")
                }
            },
            onFailure = { finishAssociate("notFound") },
        )
    }

    private fun finishAssociate(result: String) {
        val d = pendingAssociate ?: return
        pendingAssociate = null
        d(result)
    }

    @Deprecated("startIntentSenderForResult ist der Weg für den CDM-Dialog")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQUEST_ASSOCIATE || resultCode == RESULT_OK) return
        // Bei RESULT_OK meldet onAssociationCreated das Ergebnis
        finishAssociate(if (resultCode == RESULT_DISCOVERY_TIMEOUT) "notFound" else "rejected")
    }

    private companion object {
        const val REQUEST_ASSOCIATE = 4711
        const val RESULT_DISCOVERY_TIMEOUT = 2 // CompanionDeviceManager.RESULT_DISCOVERY_TIMEOUT
    }
}
