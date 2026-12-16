package de.dictula.dictula

import android.companion.CompanionDeviceService
import android.companion.DevicePresenceEvent
import androidx.annotation.RequiresApi

/**
 * Android bindet diesen Dienst, wenn das zugeordnete Gerät advertised (Kurzklick, nach einer
 * Aufnahme), auch wenn der Prozess nicht lief (Task_24). Er startet nur die gemeinsame Engine und
 * meldet das Ereignis an Dart; den Foreground Service startet Dart (CDM-Ausnahme für den Start aus
 * dem Hintergrund), weil die Bindung kurz nach dem Verbinden endet.
 */
@RequiresApi(36)
class DictulaCompanionService : CompanionDeviceService() {
    override fun onDevicePresenceEvent(event: DevicePresenceEvent) {
        if (event.event == DevicePresenceEvent.EVENT_BLE_APPEARED) {
            EngineHolder.deliverWake(this)
        }
    }
}
