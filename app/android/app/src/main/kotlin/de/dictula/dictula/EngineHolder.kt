package de.dictula.dictula

import android.content.Context
import android.os.Handler
import android.os.Looper
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.embedding.engine.FlutterEngineCache
import io.flutter.embedding.engine.dart.DartExecutor
import io.flutter.plugin.common.MethodChannel

/**
 * Eine Flutter-Engine je Prozess (Task_24, docs/research/Task_24-hintergrund-sync.md, Abschnitt 5 C):
 * Oberfläche und Weck-Kette teilen Isolate, Controller und BLE-Verbindung. Die Activity holt sie
 * über provideFlutterEngine; DictulaCompanionService erzeugt sie, wenn das Gerät sichtbar wird und
 * die App nicht läuft. Ohne Activity wird sie nach "done" freigegeben.
 *
 * Kanal de.dictula/wake: Dart → Kotlin isSupported, enable(address), disable, takePendingWake,
 * done; Kotlin → Dart deviceAppeared.
 */
object EngineHolder {
    private const val ID = "dictula_main"
    private val main = Handler(Looper.getMainLooper())

    private var engine: FlutterEngine? = null
    private var wake: MethodChannel? = null
    private var dartReady = false
    private var pendingWake = false

    /** Weck-Kette läuft: Engine beim Schließen der Activity nicht freigeben. */
    private var wakeActive = false

    var activity: MainActivity? = null

    fun ensure(context: Context): FlutterEngine {
        engine?.let { return it }
        val app = context.applicationContext
        val e = FlutterEngine(app)
        OpusChannel.register(e)
        wake = MethodChannel(e.dartExecutor.binaryMessenger, "de.dictula/wake").also { ch ->
            ch.setMethodCallHandler { call, result ->
                when (call.method) {
                    "isSupported" -> result.success(CompanionLink.isSupported(app))
                    "enable" -> {
                        val act = activity
                        val address = call.argument<String>("address")
                        if (act == null || address == null) result.success("rejected")
                        else act.associate(address) { r -> main.post { result.success(r) } }
                    }
                    "disable" -> {
                        CompanionLink.disable(app)
                        result.success(null)
                    }
                    "takePendingWake" -> {
                        dartReady = true
                        val p = pendingWake
                        pendingWake = false
                        result.success(p)
                    }
                    "done" -> {
                        wakeActive = false
                        result.success(null)
                        main.post { if (activity == null) release() }
                    }
                    else -> result.notImplemented()
                }
            }
        }
        e.dartExecutor.executeDartEntrypoint(DartExecutor.DartEntrypoint.createDefault())
        FlutterEngineCache.getInstance().put(ID, e)
        engine = e
        return e
    }

    /** Gerät ist sichtbar geworden (aus dem CompanionDeviceService). */
    fun deliverWake(context: Context) {
        main.post {
            ensure(context)
            wakeActive = true
            if (dartReady) wake?.invokeMethod("deviceAppeared", null) else pendingWake = true
        }
    }

    /** Activity geschlossen: ohne laufende Kette die Engine freigeben (wie vor Task_24). */
    fun activityGone(activity: MainActivity) {
        if (this.activity === activity) this.activity = null
        if (!wakeActive && !activity.isChangingConfigurations) release()
    }

    private fun release() {
        val e = engine ?: return
        engine = null
        wake = null
        dartReady = false
        pendingWake = false
        FlutterEngineCache.getInstance().remove(ID)
        e.destroy()
    }
}
