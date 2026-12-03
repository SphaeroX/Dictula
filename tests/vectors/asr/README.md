# ASR-Referenz (Task_17)

`diktat_tts_de.wav`: **synthetische** Sprache (Windows-SAPI-Stimme „Microsoft Hedda Desktop“, de-DE), 16 kHz, 16 Bit, mono, ca. 10 s – keine echte Aufnahme.
Text: „Einkaufsliste für Samstag: Milch, Haferflocken und zwei Paprika. Außerdem den Termin beim Zahnarzt auf Dienstag verschieben.“

Erwartete Schlüsselwörter (Toleranz statt Wortgleichheit, Groß/Klein egal): siehe `keywords.json`. Geprüft von `tests/app/test/transcribe/sherpa_integration_test.dart` (nur mit `DICTULA_ASR_MODEL=<Modellordner>`).
