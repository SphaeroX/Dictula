package de.dictula.dictula

import android.media.MediaCodec
import android.media.MediaFormat
import android.os.Handler
import android.os.Looper
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executors

/**
 * Opus-Dekoder für die Spracherkennung (Task_17): Die App liest die eigenen Ogg-Opus-Dateien in
 * Dart und reicht OpusHead + Pakete hierher; MediaCodec ("audio/opus", ab Android 5) liefert
 * PCM16 mono 48 kHz. Pre-Skip übernimmt der Decoder über csd-1. Ab Task_24 an der gemeinsamen
 * Engine (EngineHolder), damit er auch ohne Activity läuft.
 */
object OpusChannel {
    private val worker = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())

    fun register(engine: FlutterEngine) {
        MethodChannel(engine.dartExecutor.binaryMessenger, "de.dictula/opus").setMethodCallHandler { call, result ->
            if (call.method != "decode") {
                result.notImplemented()
                return@setMethodCallHandler
            }
            val head = call.argument<ByteArray>("head")!!
            val packets = call.argument<List<ByteArray>>("packets")!!
            val preskip = call.argument<Int>("preskip") ?: 0
            worker.execute {
                try {
                    val pcm = decodeOpus(head, packets, preskip)
                    main.post { result.success(pcm) }
                } catch (e: Exception) {
                    main.post { result.error("OPUS", e.message, null) }
                }
            }
        }
    }

    private fun longLe(v: Long): ByteBuffer =
        ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(v).also { it.flip() }

    private fun decodeOpus(head: ByteArray, packets: List<ByteArray>, preskip: Int): ByteArray {
        val format = MediaFormat.createAudioFormat(MediaFormat.MIMETYPE_AUDIO_OPUS, 48000, 1)
        format.setByteBuffer("csd-0", ByteBuffer.wrap(head))
        format.setByteBuffer("csd-1", longLe(preskip * 1_000_000_000L / 48000))
        format.setByteBuffer("csd-2", longLe(80_000_000L))
        val codec = MediaCodec.createDecoderByType(MediaFormat.MIMETYPE_AUDIO_OPUS)
        val out = ByteArrayOutputStream()
        try {
            codec.configure(format, null, null, 0)
            codec.start()
            val info = MediaCodec.BufferInfo()
            var next = 0
            var inputDone = false
            var outputDone = false
            var ptsUs = 0L
            while (!outputDone) {
                if (!inputDone) {
                    val i = codec.dequeueInputBuffer(10_000)
                    if (i >= 0) {
                        val buf = codec.getInputBuffer(i)!!
                        if (next < packets.size) {
                            val p = packets[next++]
                            buf.clear()
                            buf.put(p)
                            codec.queueInputBuffer(i, 0, p.size, ptsUs, 0)
                            ptsUs += 20_000
                        } else {
                            codec.queueInputBuffer(i, 0, 0, ptsUs, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                            inputDone = true
                        }
                    }
                }
                val o = codec.dequeueOutputBuffer(info, 10_000)
                if (o >= 0) {
                    val buf = codec.getOutputBuffer(o)!!
                    val chunk = ByteArray(info.size)
                    buf.position(info.offset)
                    buf.get(chunk)
                    out.write(chunk)
                    codec.releaseOutputBuffer(o, false)
                    if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) outputDone = true
                }
            }
        } finally {
            codec.stop()
            codec.release()
        }
        return out.toByteArray()
    }
}
