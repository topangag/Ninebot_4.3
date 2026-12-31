package com.example.carwithin

import android.app.Notification
import android.content.ComponentName
import android.content.Context
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.Settings
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification

/**
 * Optional Android NotificationListenerService that bridges live MediaSession (music title, artist,
 * duration, progress, and album artwork) and navigation notifications into [Os39MetadataBridge]
 * for OS 3.9+ dual-card display over UDP 16871.
 */
class Os39MediaListenerService : NotificationListenerService() {
    private val mainHandler = Handler(Looper.getMainLooper())
    private var mediaSessionManager: MediaSessionManager? = null
    private var activeController: MediaController? = null
    private var lastArtTrackId: Long = 0L
    private var lastArtRgb565: ByteArray? = null
    private var lastArtHd: Os39MetadataBridge.CoverHD? = null
    private var activeNavPackage: String? = null

    private val controllerCallback = object : MediaController.Callback() {
        override fun onMetadataChanged(metadata: MediaMetadata?) {
            pushCurrentController()
        }

        override fun onPlaybackStateChanged(state: PlaybackState?) {
            pushCurrentController()
        }

        override fun onSessionDestroyed() {
            refreshSessions()
        }
    }

    private val sessionsChangedListener = MediaSessionManager.OnActiveSessionsChangedListener { controllers ->
        bindBestController(controllers.orEmpty())
    }

    override fun onListenerConnected() {
        super.onListenerConnected()
        val mgr = getSystemService(Context.MEDIA_SESSION_SERVICE) as? MediaSessionManager ?: return
        mediaSessionManager = mgr
        val component = ComponentName(this, Os39MediaListenerService::class.java)
        runCatching {
            mgr.addOnActiveSessionsChangedListener(sessionsChangedListener, component, mainHandler)
            bindBestController(mgr.getActiveSessions(component))
        }
    }

    override fun onListenerDisconnected() {
        detachController()
        runCatching { mediaSessionManager?.removeOnActiveSessionsChangedListener(sessionsChangedListener) }
        mediaSessionManager = null
        activeNavPackage = null
        Os39MetadataBridge.clearMusic()
        Os39MetadataBridge.clearNav()
        super.onListenerDisconnected()
    }

    override fun onDestroy() {
        detachController()
        runCatching { mediaSessionManager?.removeOnActiveSessionsChangedListener(sessionsChangedListener) }
        super.onDestroy()
    }

    override fun onNotificationPosted(sbn: StatusBarNotification?) {
        val pkg = sbn?.packageName ?: return
        if (pkg !in NAV_PACKAGES) return
        val extras = sbn.notification?.extras ?: return
        val title = extras.getCharSequence(Notification.EXTRA_TITLE)?.toString()
        val text = extras.getCharSequence(Notification.EXTRA_TEXT)?.toString()
            ?: extras.getCharSequence(Notification.EXTRA_BIG_TEXT)?.toString()
        val parsed = Os39MetadataBridge.parseNavNotification(title, text) ?: return
        activeNavPackage = pkg
        Os39MetadataBridge.updateNav(
            dir = parsed.dir,
            nextDistM = parsed.nextDistM,
            road = parsed.road,
        )
    }

    override fun onNotificationRemoved(sbn: StatusBarNotification?) {
        val pkg = sbn?.packageName ?: return
        if (pkg == activeNavPackage) {
            activeNavPackage = null
            Os39MetadataBridge.clearNav()
        }
    }

    private fun refreshSessions() {
        val mgr = mediaSessionManager ?: return
        val component = ComponentName(this, Os39MediaListenerService::class.java)
        runCatching { bindBestController(mgr.getActiveSessions(component)) }
    }

    private fun bindBestController(controllers: List<MediaController>) {
        val best = controllers.firstOrNull { it.playbackState?.state == PlaybackState.STATE_PLAYING }
            ?: controllers.firstOrNull {
                val s = it.playbackState?.state
                s == PlaybackState.STATE_PAUSED || s == PlaybackState.STATE_BUFFERING
            }
            ?: controllers.firstOrNull()

        if (best?.sessionToken != activeController?.sessionToken) {
            detachController()
            activeController = best
            best?.registerCallback(controllerCallback, mainHandler)
        }
        pushCurrentController()
    }

    private fun detachController() {
        activeController?.let { runCatching { it.unregisterCallback(controllerCallback) } }
        activeController = null
    }

    private fun pushCurrentController() {
        val ctrl = activeController
        if (ctrl == null) {
            Os39MetadataBridge.clearMusic()
            return
        }
        val state = ctrl.playbackState
        val meta = ctrl.metadata
        val playState = when (state?.state) {
            PlaybackState.STATE_PLAYING -> Os39MetadataBridge.PlayState.PLAYING
            PlaybackState.STATE_PAUSED, PlaybackState.STATE_BUFFERING -> Os39MetadataBridge.PlayState.PAUSED
            else -> Os39MetadataBridge.PlayState.STOPPED
        }
        val title = meta?.getString(MediaMetadata.METADATA_KEY_TITLE)?.trim().orEmpty()
        val artist = (meta?.getString(MediaMetadata.METADATA_KEY_ARTIST)
            ?: meta?.getString(MediaMetadata.METADATA_KEY_ALBUM_ARTIST))?.trim().orEmpty()
        val durMs = meta?.getLong(MediaMetadata.METADATA_KEY_DURATION)?.coerceAtLeast(0L) ?: 0L
        val posMs = estimatePositionMs(state, durMs)

        val tid = Os39MetadataBridge.fnv1a32(title + "\u0000" + artist)
        val artRgb565: ByteArray?
        val artHd: Os39MetadataBridge.CoverHD?
        if (tid == lastArtTrackId && lastArtRgb565 != null) {
            artRgb565 = lastArtRgb565
            artHd = lastArtHd
        } else {
            val bmp = meta?.getBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART)
                ?: meta?.getBitmap(MediaMetadata.METADATA_KEY_ART)
                ?: meta?.getBitmap(MediaMetadata.METADATA_KEY_DISPLAY_ICON)
            artRgb565 = bmp?.let { Os39MetadataBridge.renderCoverRGB565(it) }
            artHd = bmp?.let { Os39MetadataBridge.renderCoverHDJpeg(it) }
            if (artRgb565 != null) {
                lastArtTrackId = tid
                lastArtRgb565 = artRgb565
                lastArtHd = artHd
            }
        }

        Os39MetadataBridge.updateMusic(
            title = title,
            artist = artist,
            playState = playState,
            posS = (posMs / 1000L).toInt(),
            durS = (durMs / 1000L).toInt(),
            artworkRgb565 = artRgb565,
            artworkHd = artHd,
        )
    }

    private fun estimatePositionMs(state: PlaybackState?, durMs: Long): Long {
        if (state == null || state.position < 0L) return 0L
        var pos = state.position
        if (state.state == PlaybackState.STATE_PLAYING && state.lastPositionUpdateTime > 0L) {
            val delta = (SystemClock.elapsedRealtime() - state.lastPositionUpdateTime).coerceAtLeast(0L)
            val speed = if (state.playbackSpeed > 0f) state.playbackSpeed else 1f
            pos += (delta * speed).toLong()
        }
        return if (durMs > 0L) pos.coerceIn(0L, durMs) else pos.coerceAtLeast(0L)
    }

    companion object {
        private val NAV_PACKAGES = setOf(
            "com.autonavi.minimap",
            "com.baidu.BaiduMap",
            "com.tencent.map",
            "com.google.android.apps.maps",
        )

        fun isNotificationAccessEnabled(context: Context): Boolean {
            val flat = Settings.Secure.getString(context.contentResolver, "enabled_notification_listeners") ?: return false
            val target = ComponentName(context, Os39MediaListenerService::class.java).flattenToString()
            return flat.split(':').any { it.equals(target, ignoreCase = true) || it.contains(context.packageName) && it.contains("Os39MediaListenerService") }
        }
    }
}
