package com.example.carwithin

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.CRC32
import kotlin.math.abs
import kotlin.math.max

/**
 * Bridges live Android Navigation and MediaSession (NowPlaying + album artwork)
 * into OS 3.9+ "N3MD" v1 binary packets sent to the Ninebot N3 4.3" instrument over UDP 16871.
 *
 * Binary layout and low-bandwidth policy match iOS `Os39MetadataBridge.swift` (1.2.2)
 * and firmware `os39_meta.h` (OS 3.9.18) byte-for-byte.
 * Never logs raw road names, song titles, or artist names.
 */
object Os39MetadataBridge {
    val MAGIC = byteArrayOf(0x4E, 0x33, 0x4D, 0x44) // "N3MD"
    const val VERSION: Byte = 1
    const val NAV_KEEPALIVE_MS = 1_000L
    const val MUSIC_KEEPALIVE_MS = 10_000L
    const val COVER_WIDTH = 51
    const val COVER_HEIGHT = 51
    const val COVER_BYTES = COVER_WIDTH * COVER_HEIGHT * 2 // 5202 B RGB565 LE
    const val COVER_CHUNK_BYTES = 867                      // 6 * 867 == 5202 exact
    const val COVER_CHUNK_COUNT = 6
    const val COVER_HD_MAX_BYTES = 24_576
    const val COVER_HD_CHUNK_BYTES = 896
    const val COVER_HD_MAX_CHUNKS = 28
    const val CAP_HD_COVER = 0x0008
    const val CAPS_ALL = 0x000F
    const val CAPS_RETRY_MS = 3_000L

    enum class PacketKind(val raw: Byte) {
        NAV(1),
        MUSIC(2),
        CLEAR_NAV(3),
        CLEAR_MUSIC(4),
        CLEAR_ALL(5),
        CAPS(6),
        COVER(7),
        COVER_HD(8),
    }

    data class CoverHD(
        val jpeg: ByteArray,
        val width: Int,
        val height: Int,
        val contentID: Long,
        val crc32: Long,
        val chunkCount: Int,
    )

    enum class NavDirection(val raw: Byte) {
        NONE(0),
        STRAIGHT(1),
        LEFT(2),
        RIGHT(3),
        UTURN(4),
        ARRIVE(5),
        SLIGHT_LEFT(6),
        SLIGHT_RIGHT(7),
        ROUNDABOUT(8),
        RAMP(9),
    }

    enum class PlayState(val raw: Byte) {
        STOPPED(0),
        PLAYING(1),
        PAUSED(2),
    }

    private data class NavState(
        var active: Boolean = false,
        var dir: NavDirection = NavDirection.NONE,
        var routeGen: Int = 0,
        var stepIdx: Int = 0,
        var nextDistM: Long? = null,
        var remTimeS: Long? = null,
        var remDistM: Long? = null,
        var road: String = "",
    )

    private data class MusicState(
        var active: Boolean = false,
        var playState: PlayState = PlayState.STOPPED,
        var title: String = "",
        var artist: String = "",
        var posS: Int = 0,
        var durS: Int = 0,
        var trackID: Long = 0L,
        var coverRGB565: ByteArray? = null,
        var coverHD: CoverHD? = null,
        var coverTrackID: Long = 0L,
    )

    private val lock = Any()
    private var nav = NavState()
    private var music = MusicState()
    private var navSeq = 0
    private var musicSeq = 0
    private var coverSeq = 0
    private var capsSent = false
    private var lastCapsSentAt = -10_000L
    private var peerSupportsHD = false
    private var navDirty = false
    private var musicDirty = false
    private var coverNextChunk = COVER_CHUNK_COUNT
    private var hdNextChunk = 0
    private var hdSentContentID = 0L
    private var lastSentCoverTrackID = 0L
    private var pendingClearNav = false
    private var pendingClearMusic = false
    private var pendingClearAll = false
    private var lastNavSentAt = -10_000L
    private var lastMusicSentAt = -10_000L
    private var lastHDSentAt = -10_000L

    // Privacy-safe counters only
    @Volatile var navRxCount: Int = 0
        private set
    @Volatile var musicRxCount: Int = 0
        private set
    @Volatile var coverRxCount: Int = 0
        private set

    @JvmStatic
    fun hasPendingHDChunks(): Boolean = synchronized(lock) {
        val hd = music.coverHD
        peerSupportsHD && music.active && music.playState != PlayState.STOPPED &&
            coverNextChunk >= COVER_CHUNK_COUNT && hd != null &&
            music.coverTrackID == music.trackID &&
            hdSentContentID != hd.contentID && hdNextChunk < hd.chunkCount
    }

    @JvmStatic
    fun resetPeerCaps() {
        synchronized(lock) {
            capsSent = false
            peerSupportsHD = false
            lastCapsSentAt = -10_000L
            hdNextChunk = 0
            hdSentContentID = 0L
        }
    }

    @JvmStatic
    fun receiveInstrumentPacket(data: ByteArray) {
        if (data.size < 12) return
        if (data[0] != MAGIC[0] || data[1] != MAGIC[1] || data[2] != MAGIC[2] || data[3] != MAGIC[3]) return
        if (data[4] != VERSION || data[5] != PacketKind.CAPS.raw) return
        val flags = (data[8].toInt() and 0xFF) or ((data[9].toInt() and 0xFF) shl 8)
        val hd = (flags and CAP_HD_COVER) != 0
        synchronized(lock) {
            val becameHD = hd && !peerSupportsHD
            peerSupportsHD = hd
            if (becameHD) {
                hdNextChunk = 0
                hdSentContentID = 0L
                lastHDSentAt = -10_000L
            }
        }
    }

    fun reset() {
        synchronized(lock) {
            val hadAny = nav.active || music.active || capsSent
            nav = NavState()
            music = MusicState()
            capsSent = false
            lastCapsSentAt = -10_000L
            peerSupportsHD = false
            navDirty = false
            musicDirty = false
            coverNextChunk = COVER_CHUNK_COUNT
            hdNextChunk = 0
            hdSentContentID = 0L
            lastSentCoverTrackID = 0L
            pendingClearNav = false
            pendingClearMusic = false
            pendingClearAll = hadAny
            lastNavSentAt = -10_000L
            lastMusicSentAt = -10_000L
            lastHDSentAt = -10_000L
        }
    }

    /** Reset session transmit flags when starting a new instrument projection without erasing live media state. */
    fun resetSession() {
        synchronized(lock) {
            capsSent = false
            lastCapsSentAt = -10_000L
            peerSupportsHD = false
            navSeq = 0
            musicSeq = 0
            coverSeq = 0
            lastNavSentAt = -10_000L
            lastMusicSentAt = -10_000L
            lastHDSentAt = -10_000L
            pendingClearAll = false
            if (nav.active && nav.dir != NavDirection.NONE) navDirty = true
            if (music.active && music.playState != PlayState.STOPPED) {
                musicDirty = true
                if (music.coverRGB565 != null && music.coverTrackID == music.trackID) {
                    lastSentCoverTrackID = 0L
                    coverNextChunk = 0
                    hdNextChunk = 0
                    hdSentContentID = 0L
                }
            }
        }
    }

    fun updateNav(
        dir: NavDirection,
        nextDistM: Long? = null,
        remTimeS: Long? = null,
        remDistM: Long? = null,
        road: String = "",
        stepIdx: Int = 0,
    ) {
        synchronized(lock) {
            navRxCount++
            if (dir == NavDirection.NONE) {
                clearNavLocked()
                return
            }
            if (!nav.active) {
                nav.routeGen = (nav.routeGen + 1) and 0xFF
            }
            val changed = !nav.active ||
                nav.dir != dir ||
                nav.stepIdx != (stepIdx and 0xFFFF) ||
                nav.nextDistM != nextDistM ||
                nav.remTimeS != remTimeS ||
                nav.remDistM != remDistM ||
                nav.road != road
            nav.active = true
            nav.dir = dir
            nav.stepIdx = stepIdx and 0xFFFF
            nav.nextDistM = nextDistM
            nav.remTimeS = remTimeS
            nav.remDistM = remDistM
            nav.road = road
            if (changed) {
                pendingClearNav = false
                navDirty = true
            }
        }
    }

    fun clearNav() {
        synchronized(lock) {
            clearNavLocked()
        }
    }

    private fun clearNavLocked() {
        val wasActive = nav.active
        nav = NavState()
        if (wasActive) pendingClearNav = true
        navDirty = false
    }

    /**
     * Update live music state from Android MediaSession.
     * Cover art is encoded to 51x51 RGB565 LE and sent strictly once per unique trackID.
     */
    fun updateMusic(
        title: String,
        artist: String,
        playState: PlayState,
        posS: Int,
        durS: Int,
        artworkRgb565: ByteArray? = null,
        artworkHd: CoverHD? = null,
    ) {
        synchronized(lock) {
            musicRxCount++
            if (playState == PlayState.STOPPED) {
                val wasActive = music.active
                music.active = false
                music.playState = PlayState.STOPPED
                if (wasActive) pendingClearMusic = true
                musicDirty = false
                return
            }

            var changed = false
            if (title != music.title) {
                music.title = title
                changed = true
            }
            if (artist != music.artist) {
                music.artist = artist
                changed = true
            }
            if (playState != music.playState) {
                music.playState = playState
                changed = true
            }
            val clampedDur = durS.coerceIn(0, 65535)
            if (clampedDur != music.durS) {
                music.durS = clampedDur
                changed = true
            }
            val clampedPos = posS.coerceIn(0, 65535)
            val jump = abs(clampedPos - music.posS)
            music.posS = clampedPos
            if (jump >= 4) changed = true

            if (music.title.isNotEmpty() || music.playState == PlayState.PLAYING || music.playState == PlayState.PAUSED) {
                val tid = fnv1a32(music.title + "\u0000" + music.artist)
                if (tid != music.trackID) {
                    music.trackID = tid
                    music.coverRGB565 = null
                    music.coverHD = null
                    music.coverTrackID = 0L
                    coverNextChunk = COVER_CHUNK_COUNT
                    hdNextChunk = 0
                    hdSentContentID = 0L
                    changed = true
                }
                if (artworkRgb565 != null && artworkRgb565.size == COVER_BYTES &&
                    music.coverTrackID != tid && lastSentCoverTrackID != tid) {
                    coverRxCount++
                    music.coverRGB565 = artworkRgb565
                    music.coverHD = artworkHd
                    music.coverTrackID = tid
                    coverNextChunk = 0
                    hdNextChunk = 0
                    hdSentContentID = 0L
                }
                if (!music.active) {
                    music.active = true
                    changed = true
                }
                if (changed) {
                    pendingClearMusic = false
                    musicDirty = true
                }
            }
        }
    }

    fun clearMusic() {
        synchronized(lock) {
            val wasActive = music.active
            music = MusicState()
            coverNextChunk = COVER_CHUNK_COUNT
            hdNextChunk = 0
            hdSentContentID = 0L
            lastSentCoverTrackID = 0L
            if (wasActive) pendingClearMusic = true
            musicDirty = false
        }
    }

    /** Drains pending caps / nav / music / cover / clear packets to send over UDP 16871. */
    fun drainPackets(nowMs: Long): List<ByteArray> {
        synchronized(lock) {
            val out = ArrayList<ByteArray>(6)
            if (pendingClearAll) {
                pendingClearAll = false
                out.add(encodeHeader(PacketKind.CLEAR_ALL, 0, 0, ByteArray(0)))
                return out
            }
            if ((nav.active || music.active) && (!capsSent || (!peerSupportsHD && nowMs - lastCapsSentAt >= CAPS_RETRY_MS))) {
                capsSent = true
                lastCapsSentAt = nowMs
                out.add(encodeHeader(PacketKind.CAPS, 0, CAPS_ALL, ByteArray(0)))
            }
            if (pendingClearNav) {
                pendingClearNav = false
                navDirty = false
                out.add(encodeHeader(PacketKind.CLEAR_NAV, 0, 0, ByteArray(0)))
            } else if (nav.active && nav.dir != NavDirection.NONE &&
                (navDirty || nowMs - lastNavSentAt >= NAV_KEEPALIVE_MS)) {
                navDirty = false
                lastNavSentAt = nowMs
                navSeq = (navSeq + 1) and 0xFFFF
                if (navSeq == 0) navSeq = 1
                out.add(encodeNav(nav, navSeq))
            }
            if (pendingClearMusic) {
                pendingClearMusic = false
                musicDirty = false
                coverNextChunk = COVER_CHUNK_COUNT
                hdNextChunk = 0
                hdSentContentID = 0L
                lastSentCoverTrackID = 0L
                out.add(encodeHeader(PacketKind.CLEAR_MUSIC, 0, 0, ByteArray(0)))
            } else if (music.active && music.playState != PlayState.STOPPED) {
                if (musicDirty || nowMs - lastMusicSentAt >= MUSIC_KEEPALIVE_MS) {
                    musicDirty = false
                    lastMusicSentAt = nowMs
                    musicSeq = (musicSeq + 1) and 0xFFFF
                    if (musicSeq == 0) musicSeq = 1
                    out.add(encodeMusic(music, musicSeq))
                }
                val rgb565 = music.coverRGB565
                if (rgb565 != null && music.coverTrackID == music.trackID) {
                    if (coverNextChunk < COVER_CHUNK_COUNT) {
                        if (coverNextChunk == 0) lastSentCoverTrackID = music.trackID
                        val endIdx = minOf(coverNextChunk + 3, COVER_CHUNK_COUNT)
                        for (idx in coverNextChunk until endIdx) {
                            coverSeq = (coverSeq + 1) and 0xFFFF
                            if (coverSeq == 0) coverSeq = 1
                            out.add(encodeCoverChunk(rgb565, music.trackID, idx, coverSeq))
                        }
                        coverNextChunk = endIdx
                    } else if (peerSupportsHD) {
                        val hd = music.coverHD
                        if (hd != null && hdSentContentID != hd.contentID &&
                            hdNextChunk < hd.chunkCount && nowMs - lastHDSentAt >= 45L) {
                            val endIdx = minOf(hdNextChunk + 2, hd.chunkCount)
                            for (idx in hdNextChunk until endIdx) {
                                coverSeq = (coverSeq + 1) and 0xFFFF
                                if (coverSeq == 0) coverSeq = 1
                                out.add(encodeCoverHDChunk(hd, music.trackID, idx, coverSeq))
                            }
                            hdNextChunk = endIdx
                            lastHDSentAt = nowMs
                            if (hdNextChunk >= hd.chunkCount) hdSentContentID = hd.contentID
                        }
                    }
                }
            }
            return out
        }
    }

    @JvmStatic
    fun clearAllPacket(): ByteArray = encodeHeader(PacketKind.CLEAR_ALL, 0, 0, ByteArray(0))

    // MARK: - Binary Encoding (Exact Match to os39_meta.h)

    internal fun encodeHeader(kind: PacketKind, seq: Int, flags: Int, payload: ByteArray): ByteArray {
        val bb = ByteBuffer.allocate(12 + payload.size).order(ByteOrder.LITTLE_ENDIAN)
        bb.put(MAGIC)
        bb.put(VERSION)
        bb.put(kind.raw)
        bb.putShort((seq and 0xFFFF).toShort())
        bb.putShort((flags and 0xFFFF).toShort())
        bb.putShort((payload.size and 0xFFFF).toShort())
        if (payload.isNotEmpty()) bb.put(payload)
        return bb.array()
    }

    private fun encodeNav(state: NavState, seq: Int): ByteArray {
        var flags = 0
        val ndist = state.nextDistM?.also { flags = flags or 1 } ?: 0xFFFFFFFFL
        val rtime = state.remTimeS?.also { flags = flags or 2 } ?: 0xFFFFFFFFL
        val rdist = state.remDistM?.also { flags = flags or 4 } ?: 0xFFFFFFFFL

        val roadBytes = truncateUTF8(state.road, 31)
        val bb = ByteBuffer.allocate(17 + roadBytes.size).order(ByteOrder.LITTLE_ENDIAN)
        bb.put(state.dir.raw)
        bb.put((state.routeGen and 0xFF).toByte())
        bb.putShort((state.stepIdx and 0xFFFF).toShort())
        bb.putInt((ndist and 0xFFFFFFFFL).toInt())
        bb.putInt((rtime and 0xFFFFFFFFL).toInt())
        bb.putInt((rdist and 0xFFFFFFFFL).toInt())
        bb.put(roadBytes.size.toByte())
        bb.put(roadBytes)
        return encodeHeader(PacketKind.NAV, seq, flags, bb.array())
    }

    private fun encodeMusic(state: MusicState, seq: Int): ByteArray {
        val titleBytes = truncateUTF8(state.title, 31)
        val artistBytes = truncateUTF8(state.artist, 23)
        val bb = ByteBuffer.allocate(11 + titleBytes.size + artistBytes.size).order(ByteOrder.LITTLE_ENDIAN)
        bb.put(state.playState.raw)
        bb.putInt((state.trackID and 0xFFFFFFFFL).toInt())
        bb.putShort((state.posS and 0xFFFF).toShort())
        bb.putShort((state.durS and 0xFFFF).toShort())
        bb.put(titleBytes.size.toByte())
        bb.put(artistBytes.size.toByte())
        bb.put(titleBytes)
        bb.put(artistBytes)
        return encodeHeader(PacketKind.MUSIC, seq, 0, bb.array())
    }

    internal fun encodeCoverChunk(rgb565: ByteArray, trackID: Long, chunkIndex: Int, seq: Int): ByteArray {
        val offset = chunkIndex * COVER_CHUNK_BYTES
        val end = minOf(offset + COVER_CHUNK_BYTES, rgb565.size)
        val len = (end - offset).coerceAtLeast(0)
        val bb = ByteBuffer.allocate(8 + len).order(ByteOrder.LITTLE_ENDIAN)
        bb.putInt((trackID and 0xFFFFFFFFL).toInt())
        bb.put(chunkIndex.toByte())
        bb.put(COVER_CHUNK_COUNT.toByte())
        bb.putShort((offset and 0xFFFF).toShort())
        if (len > 0) bb.put(rgb565, offset, len)
        return encodeHeader(PacketKind.COVER, seq, 0, bb.array())
    }

    internal fun encodeCoverHDChunk(hd: CoverHD, trackID: Long, chunkIndex: Int, seq: Int): ByteArray {
        val offset = chunkIndex * COVER_HD_CHUNK_BYTES
        val end = minOf(offset + COVER_HD_CHUNK_BYTES, hd.jpeg.size)
        val len = (end - offset).coerceAtLeast(0)
        val bb = ByteBuffer.allocate(20 + len).order(ByteOrder.LITTLE_ENDIAN)
        bb.putInt((trackID and 0xFFFFFFFFL).toInt())
        bb.putInt((hd.contentID and 0xFFFFFFFFL).toInt())
        bb.putShort((hd.jpeg.size and 0xFFFF).toShort())
        bb.putShort((hd.width and 0xFFFF).toShort())
        bb.putShort((hd.height and 0xFFFF).toShort())
        bb.put(chunkIndex.toByte())
        bb.put(hd.chunkCount.toByte())
        bb.putInt((hd.crc32 and 0xFFFFFFFFL).toInt())
        if (len > 0) bb.put(hd.jpeg, offset, len)
        return encodeHeader(PacketKind.COVER_HD, seq, 0, bb.array())
    }

    /** Encodes raw Bitmap artwork into square 256x256 (or 192x192) baseline JPEG <= 24 KiB without baked corners/vignette. */
    fun renderCoverHDJpeg(src: Bitmap): CoverHD? {
        if (src.width <= 0 || src.height <= 0 || src.isRecycled) return null
        val tiers = listOf(256 to intArrayOf(85, 75, 65), 192 to intArrayOf(80, 68, 55))
        val baos = ByteArrayOutputStream(16_384)
        for ((dim, qualities) in tiers) {
            val outBmp = Bitmap.createBitmap(dim, dim, Bitmap.Config.ARGB_8888)
            try {
                val canvas = Canvas(outBmp)
                canvas.drawColor(Color.rgb(14, 21, 30))
                val srcW = src.width.toFloat().coerceAtLeast(1f)
                val srcH = src.height.toFloat().coerceAtLeast(1f)
                val scale = max(dim / srcW, dim / srcH)
                val drawW = srcW * scale
                val drawH = srcH * scale
                val dstRect = RectF((dim - drawW) * 0.5f, (dim - drawH) * 0.5f, (dim + drawW) * 0.5f, (dim + drawH) * 0.5f)
                val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
                canvas.drawBitmap(src, null, dstRect, paint)
                for (q in qualities) {
                    baos.reset()
                    if (outBmp.compress(Bitmap.CompressFormat.JPEG, q, baos)) {
                        val jpg = baos.toByteArray()
                        if (jpg.size in 2..COVER_HD_MAX_BYTES && jpg[0] == 0xFF.toByte() && jpg[1] == 0xD8.toByte()) {
                            val chunks = (jpg.size + COVER_HD_CHUNK_BYTES - 1) / COVER_HD_CHUNK_BYTES
                            if (chunks in 1..COVER_HD_MAX_CHUNKS) {
                                val crc = CRC32().apply { update(jpg) }.value and 0xFFFFFFFFL
                                return CoverHD(jpg, dim, dim, fnv1a32Bytes(jpg), crc, chunks)
                            }
                        }
                    }
                }
            } finally {
                outBmp.recycle()
            }
        }
        return null
    }

    private fun fnv1a32Bytes(bytes: ByteArray): Long {
        var h = 2166136261L
        for (b in bytes) {
            h = (h xor (b.toLong() and 0xFFL)) and 0xFFFFFFFFL
            h = (h * 16777619L) and 0xFFFFFFFFL
        }
        return if (h == 0L) 1L else h
    }

    /** Downscales arbitrary Bitmap artwork to 51x51 RGB565 LE with 7px rounded corners over #0E151E. */
    fun renderCoverRGB565(src: Bitmap): ByteArray? {
        if (src.width <= 0 || src.height <= 0 || src.isRecycled) return null
        val w = COVER_WIDTH
        val h = COVER_HEIGHT
        val outBmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        try {
            val canvas = Canvas(outBmp)
            // Fill dark card backdrop #0E151E behind rounded corners
            canvas.drawColor(Color.rgb(14, 21, 30))
            val clipPath = Path().apply {
                addRoundRect(RectF(0f, 0f, w.toFloat(), h.toFloat()), 7f, 7f, Path.Direction.CW)
            }
            canvas.save()
            canvas.clipPath(clipPath)
            val srcW = src.width.toFloat().coerceAtLeast(1f)
            val srcH = src.height.toFloat().coerceAtLeast(1f)
            val scale = max(w / srcW, h / srcH)
            val drawW = srcW * scale
            val drawH = srcH * scale
            val dstRect = RectF((w - drawW) * 0.5f, (h - drawH) * 0.5f, (w + drawW) * 0.5f, (h + drawH) * 0.5f)
            val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
            canvas.drawBitmap(src, null, dstRect, paint)
            canvas.restore()

            val pixels = IntArray(w * h)
            outBmp.getPixels(pixels, 0, w, 0, 0, w, h)
            val out = ByteArray(COVER_BYTES)
            for (i in pixels.indices) {
                val argb = pixels[i]
                val r = ((argb ushr 16) and 0xFF) ushr 3
                val g = ((argb ushr 8) and 0xFF) ushr 2
                val b = (argb and 0xFF) ushr 3
                val px = (r shl 11) or (g shl 5) or b
                out[i * 2] = (px and 0xFF).toByte()
                out[i * 2 + 1] = ((px ushr 8) and 0xFF).toByte()
            }
            return out
        } finally {
            outBmp.recycle()
        }
    }

    fun renderCoverRGB565(imageBytes: ByteArray): ByteArray? {
        val bmp = BitmapFactory.decodeByteArray(imageBytes, 0, imageBytes.size) ?: return null
        return try {
            renderCoverRGB565(bmp)
        } finally {
            bmp.recycle()
        }
    }

    internal fun truncateUTF8(s: String, maxBytes: Int): ByteArray {
        val raw = s.toByteArray(Charsets.UTF_8)
        if (raw.size <= maxBytes) return raw
        var n = maxBytes
        while (n > 0 && (raw[n].toInt() and 0xC0) == 0x80) n--
        return raw.copyOf(n)
    }

    internal fun fnv1a32(s: String): Long {
        var h = 2166136261L
        for (b in s.toByteArray(Charsets.UTF_8)) {
            h = h xor (b.toLong() and 0xFFL)
            h = (h * 16777619L) and 0xFFFFFFFFL
        }
        return if (h == 0L) 1L else h
    }

    /**
     * Best-effort parser for Android navigation notification text (Amap / Baidu / Tencent / Google Maps).
     * Pure JVM function so it can be unit-tested offline.
     */
    internal fun parseNavNotification(title: String?, text: String?): ParsedNav? {
        val combined = listOfNotNull(title?.trim(), text?.trim()).filter { it.isNotEmpty() }.joinToString(" ")
        if (combined.isEmpty()) return null
        val lower = combined.lowercase()
        val dir = when {
            combined.contains("到达") || combined.contains("目的地") || lower.contains("arrive") -> NavDirection.ARRIVE
            combined.contains("掉头") || combined.contains("调头") || lower.contains("u-turn") -> NavDirection.UTURN
            combined.contains("环岛") || lower.contains("roundabout") -> NavDirection.ROUNDABOUT
            combined.contains("匝道") || combined.contains("出口") || lower.contains("ramp") || lower.contains("exit") -> NavDirection.RAMP
            combined.contains("左前方") || combined.contains("稍向左") || combined.contains("靠左") || lower.contains("slight left") -> NavDirection.SLIGHT_LEFT
            combined.contains("右前方") || combined.contains("稍向右") || combined.contains("靠右") || lower.contains("slight right") -> NavDirection.SLIGHT_RIGHT
            combined.contains("左转") || combined.contains("向左") || lower.contains("turn left") -> NavDirection.LEFT
            combined.contains("右转") || combined.contains("向右") || lower.contains("turn right") -> NavDirection.RIGHT
            combined.contains("直行") || combined.contains("沿") || lower.contains("straight") || lower.contains("continue") -> NavDirection.STRAIGHT
            else -> NavDirection.NONE
        }
        if (dir == NavDirection.NONE) return null

        val kmMatch = Regex("""(\d+(?:\.\d+)?)\s*(?:公里|千米|km)""", RegexOption.IGNORE_CASE).find(combined)
        val mMatch = Regex("""(\d+)\s*(?:米|m\b)""", RegexOption.IGNORE_CASE).find(combined)
        val distM = when {
            kmMatch != null -> (kmMatch.groupValues[1].toDoubleOrNull()?.times(1000.0))?.toLong()
            mMatch != null -> mMatch.groupValues[1].toLongOrNull()
            else -> null
        }

        // Extract road name: prefer "进入XXX" / "沿XXX" / second line text
        val roadMatch = Regex("""(?:进入|沿|前往)\s*([^\s，,。;；]+)""").find(combined)
        val road = roadMatch?.groupValues?.get(1)?.takeIf { it.isNotBlank() }
            ?: text?.trim()?.takeIf { it.isNotEmpty() && it != title?.trim() }
            ?: ""

        return ParsedNav(dir = dir, nextDistM = distM, road = road)
    }

    internal data class ParsedNav(
        val dir: NavDirection,
        val nextDistM: Long?,
        val road: String,
    )
}
