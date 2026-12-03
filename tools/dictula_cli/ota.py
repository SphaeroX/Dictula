"""Firmware-Update: Image prüfen (docs/protocol.md, OTA)."""

ESP_IMAGE_MAGIC = 0xE9


def check_image(data: bytes) -> None:
    """Grobe Prüfung, dass es ein ESP-App-Image ist (das Gerät prüft beim OTA_END vollständig)."""
    if len(data) < 256 or data[0] != ESP_IMAGE_MAGIC:
        raise ValueError("keine ESP32-App (dictula.bin aus firmware/build erwartet)")
