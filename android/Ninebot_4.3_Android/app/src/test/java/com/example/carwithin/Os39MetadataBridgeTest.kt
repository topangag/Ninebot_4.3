package com.example.carwithin

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.nio.ByteBuffer
import java.nio.ByteOrder

class Os39MetadataBridgeTest {
    @Before
    fun setUp() {
        Os39MetadataBridge.reset()
        // Drain any clearAll left over from prior test
        Os39MetadataBridge.drainPackets(0L)
    }

    @Test
    fun musicAndCoverLowBandwidthProtocolMatchesOs39MetaH() {
        val cover = ByteArray(Os39MetadataBridge.COVER_BYTES) { ((it * 7 + 3) and 0xFF).toByte() }
        Os39MetadataBridge.updateMusic(
            title = "夜曲",
            artist = "周杰伦",
            playState = Os39MetadataBridge.PlayState.PLAYING,
            posS = 12,
            durS = 226,
            artworkRgb565 = cover,
        )

        // First 200ms flush: CAPS + MUSIC + first 3 cover chunks
        val batch1 = Os39MetadataBridge.drainPackets(1000L)
        assertEquals(5, batch1.size)

        // Packet 0: CAPS (flags=0x000F)
        val caps = ByteBuffer.wrap(batch1[0]).order(ByteOrder.LITTLE_ENDIAN)
        assertArrayEquals("N3MD".toByteArray(), batch1[0].copyOfRange(0, 4))
        assertEquals(1, batch1[0][4].toInt())
        assertEquals(Os39MetadataBridge.PacketKind.CAPS.raw, batch1[0][5])
        assertEquals(0x000F, caps.getShort(8).toInt() and 0xFFFF)
        assertEquals(0, caps.getShort(10).toInt() and 0xFFFF)

        // Packet 1: MUSIC
        val musicPkt = ByteBuffer.wrap(batch1[1]).order(ByteOrder.LITTLE_ENDIAN)
        assertEquals(Os39MetadataBridge.PacketKind.MUSIC.raw, batch1[1][5])
        assertEquals(1, musicPkt.getShort(6).toInt() and 0xFFFF) // seq = 1
        val payloadLen = musicPkt.getShort(10).toInt() and 0xFFFF
        assertEquals(12 + payloadLen, batch1[1].size)
        assertEquals(Os39MetadataBridge.PlayState.PLAYING.raw, batch1[1][12])
        val trackId = musicPkt.getInt(13).toLong() and 0xFFFFFFFFL
        assertEquals(12, musicPkt.getShort(17).toInt() and 0xFFFF)
        assertEquals(226, musicPkt.getShort(19).toInt() and 0xFFFF)
        val titleLen = batch1[1][21].toInt() and 0xFF
        val artistLen = batch1[1][22].toInt() and 0xFF
        assertEquals("夜曲", String(batch1[1], 23, titleLen, Charsets.UTF_8))
        assertEquals("周杰伦", String(batch1[1], 23 + titleLen, artistLen, Charsets.UTF_8))

        // Second 200ms flush: remaining 3 cover chunks only (no duplicate MUSIC!)
        val batch2 = Os39MetadataBridge.drainPackets(1200L)
        assertEquals(3, batch2.size)

        // Reassemble all 6 chunks and verify exact 5202-byte match
        val reassembled = ByteArray(Os39MetadataBridge.COVER_BYTES)
        val chunks = batch1.subList(2, 5) + batch2
        assertEquals(6, chunks.size)
        chunks.forEachIndexed { idx, pkt ->
            val bb = ByteBuffer.wrap(pkt).order(ByteOrder.LITTLE_ENDIAN)
            assertEquals(Os39MetadataBridge.PacketKind.COVER.raw, pkt[5])
            assertEquals(trackId, bb.getInt(12).toLong() and 0xFFFFFFFFL)
            assertEquals(idx, pkt[16].toInt() and 0xFF)
            assertEquals(6, pkt[17].toInt() and 0xFF)
            val off = bb.getShort(18).toInt() and 0xFFFF
            assertEquals(idx * 867, off)
            System.arraycopy(pkt, 20, reassembled, off, pkt.size - 20)
        }
        assertArrayEquals(cover, reassembled)

        // Small 1s progress update on same song MUST NOT retransmit music or cover
        Os39MetadataBridge.updateMusic("夜曲", "周杰伦", Os39MetadataBridge.PlayState.PLAYING, 13, 226, cover)
        assertTrue(Os39MetadataBridge.drainPackets(2000L).isEmpty())

        // Seek >= 4s triggers MUSIC only (cover still guarded by lastSentCoverTrackID)
        Os39MetadataBridge.updateMusic("夜曲", "周杰伦", Os39MetadataBridge.PlayState.PLAYING, 45, 226, cover)
        val seekBatch = Os39MetadataBridge.drainPackets(2200L)
        assertEquals(1, seekBatch.size)
        assertEquals(Os39MetadataBridge.PacketKind.MUSIC.raw, seekBatch[0][5])

        // Without an HD reply only CAPS retries. MUSIC remains on its own 10s timer.
        val retry = Os39MetadataBridge.drainPackets(11_000L).single()
        assertEquals(Os39MetadataBridge.PacketKind.CAPS.raw, retry[5])
        assertEquals(0x000F, ByteBuffer.wrap(retry).order(ByteOrder.LITTLE_ENDIAN).getShort(8).toInt() and 0xFFFF)
        val keepaliveBatch = Os39MetadataBridge.drainPackets(12_200L)
        assertEquals(1, keepaliveBatch.size)
        assertEquals(Os39MetadataBridge.PacketKind.MUSIC.raw, keepaliveBatch[0][5])
    }

    @Test
    fun navEncodingAndUtf8TruncationMatchFirmware() {
        val longRoad = "中关村大街非常长非常长非常长的测试道路名称"
        val trunc = Os39MetadataBridge.truncateUTF8(longRoad, 31)
        assertTrue(trunc.size <= 31)
        // Must decode cleanly without replacement characters
        assertTrue(!String(trunc, Charsets.UTF_8).contains('\uFFFD'))

        Os39MetadataBridge.updateNav(
            dir = Os39MetadataBridge.NavDirection.LEFT,
            nextDistM = 180L,
            remTimeS = 420L,
            remDistM = 3500L,
            road = longRoad,
            stepIdx = 4,
        )
        val pkts = Os39MetadataBridge.drainPackets(5000L)
        assertEquals(2, pkts.size) // CAPS + NAV
        val nav = pkts[1]
        val bb = ByteBuffer.wrap(nav).order(ByteOrder.LITTLE_ENDIAN)
        assertEquals(Os39MetadataBridge.PacketKind.NAV.raw, nav[5])
        assertEquals(0x0007, bb.getShort(8).toInt() and 0xFFFF) // ndist + rtime + rdist present
        assertEquals(Os39MetadataBridge.NavDirection.LEFT.raw, nav[12])
        assertEquals(4, bb.getShort(14).toInt() and 0xFFFF)
        assertEquals(180, bb.getInt(16))
        assertEquals(420, bb.getInt(20))
        assertEquals(3500, bb.getInt(24))
        assertEquals(trunc.size, nav[28].toInt() and 0xFF)
    }

    @Test
    fun parseNavNotificationExtractsDirectionDistanceAndRoad() {
        val p1 = Os39MetadataBridge.parseNavNotification("前方 250米 左转", "进入 中关村大街")
        assertNotNull(p1)
        assertEquals(Os39MetadataBridge.NavDirection.LEFT, p1!!.dir)
        assertEquals(250L, p1.nextDistM)
        assertEquals("中关村大街", p1.road)

        val p2 = Os39MetadataBridge.parseNavNotification("1.5公里后 掉头", "沿北四环西路行驶")
        assertNotNull(p2)
        assertEquals(Os39MetadataBridge.NavDirection.UTURN, p2!!.dir)
        assertEquals(1500L, p2.nextDistM)

        assertNull(Os39MetadataBridge.parseNavNotification("正在搜索路线", "请稍候"))
    }
}
