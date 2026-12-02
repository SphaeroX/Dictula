"""BLE-Transport für den Protokoll-Client (docs/protocol.md, Transport BLE) über bleak."""

import asyncio
import queue
import threading

SERVICE = "d1c70001-7c3e-4b9a-9a52-6469637461a1"
CMD = "d1c70002-7c3e-4b9a-9a52-6469637461a1"
RSP = "d1c70003-7c3e-4b9a-9a52-6469637461a1"


class BleTransport:
    """Bytestrom über GATT: Writes ohne Antwort auf CMD, Notifications von RSP."""

    def __init__(self, address: str | None = None, timeout: float = 20.0, pair: bool = False):
        from bleak import BleakClient, BleakScanner

        self._loop = asyncio.new_event_loop()
        self._thread = threading.Thread(target=self._loop.run_forever, daemon=True)
        self._thread.start()
        self._rx: queue.Queue[bytes] = queue.Queue()

        async def connect():
            if address:
                dev = await BleakScanner.find_device_by_address(address, timeout=timeout)
            else:
                dev = await BleakScanner.find_device_by_filter(
                    lambda d, ad: (
                        SERVICE in [u.lower() for u in ad.service_uuids]
                        or (ad.local_name or d.name or "").startswith("Dictula")
                    ),
                    timeout=timeout,
                )
            if dev is None:
                raise OSError("Kein Dictula gefunden (Advertising-Fenster offen? Kurzklick)")
            if pair:
                # Alten Windows-Bond entfernen (z. B. nach BLEUNPAIR am Gerät), dann neu koppeln
                try:
                    old = BleakClient(dev)
                    await old.connect()
                    await old.unpair()
                    await old.disconnect()
                except Exception:  # noqa: BLE001 - kein alter Bond vorhanden
                    pass
            client = BleakClient(dev)
            await client.connect()
            if pair:
                await client.pair()
            await client.start_notify(RSP, lambda _c, data: self._rx.put(bytes(data)))
            return client, dev

        self.client, self.device = self._run(connect())
        mtu = getattr(self.client, "mtu_size", 23) or 23
        self.max_write = max(20, mtu - 3)

    def _run(self, coro, timeout: float = 60.0):
        return asyncio.run_coroutine_threadsafe(coro, self._loop).result(timeout)

    def write(self, data: bytes) -> None:
        self._run(self.client.write_gatt_char(CMD, data, response=False))

    def read(self, timeout: float) -> bytes:
        out = bytearray()
        try:
            out += self._rx.get(timeout=timeout)
            while True:
                out += self._rx.get_nowait()
        except queue.Empty:
            pass
        return bytes(out)

    def close(self) -> None:
        try:
            self._run(self.client.disconnect(), timeout=10)
        finally:
            self._loop.call_soon_threadsafe(self._loop.stop)


def scan(timeout: float = 8.0) -> list[tuple[str, str, int]]:
    from bleak import BleakScanner

    async def run():
        found = await BleakScanner.discover(timeout=timeout, return_adv=True)
        out = []
        for d, ad in found.values():
            name = ad.local_name or d.name or ""
            if name.startswith("Dictula") or SERVICE in [u.lower() for u in ad.service_uuids]:
                out.append((d.address, name, ad.rssi))
        return out

    return asyncio.run(run())
