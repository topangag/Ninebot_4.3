import Foundation
import CoreGraphics
import UIKit

/// Bridges live iAP2 RouteGuidance (0x5201 / 0x5202), NowPlaying (0x5001), and FileTransfer album artwork
/// into OS 3.9+ "N3MD" v1 binary packets sent to the Ninebot N3 4.3" instrument over UDP 16871.
///
/// Thread-safe: iAP2 callbacks arrive on the main queue while `NinebotOutput` drains packets
/// on its dedicated output queue. Never logs raw road names, song titles, or artist names.
final class Os39MetadataBridge: @unchecked Sendable {
    static let shared = Os39MetadataBridge()

    static let magic: [UInt8] = [0x4E, 0x33, 0x4D, 0x44] // "N3MD"
    static let version: UInt8 = 1
    static let keepaliveInterval: TimeInterval = 1.0
    static let musicKeepaliveInterval: TimeInterval = 10.0
    static let coverWidth: Int = 51
    static let coverHeight: Int = 51
    static let coverBytes: Int = 51 * 51 * 2 // 5202 B RGB565
    static let coverChunkBytes: Int = 867    // 6 * 867 == 5202 exact
    static let coverChunkCount: Int = 6

    enum PacketKind: UInt8 {
        case nav        = 1
        case music      = 2
        case clearNav   = 3
        case clearMusic = 4
        case clearAll   = 5
        case caps       = 6
        case cover      = 7
    }

    enum NavDirection: UInt8 {
        case none        = 0
        case straight    = 1
        case left        = 2
        case right       = 3
        case uturn       = 4
        case arrive      = 5
        case slightLeft  = 6
        case slightRight = 7
        case roundabout  = 8
        case ramp        = 9
    }

    enum PlayState: UInt8 {
        case stopped = 0
        case playing = 1
        case paused  = 2
    }

    private struct ManeuverEntry {
        var dir: NavDirection = .none
        var road: String = ""
        var stepDistM: UInt32?
    }

    private struct NavState {
        var active = false
        var dir: NavDirection = .none
        var routeGen: UInt8 = 0
        var stepIdx: UInt16 = 0
        var nextDistM: UInt32?
        var remTimeS: UInt32?
        var remDistM: UInt32?
        var road: String = ""
        var currentRoad: String = ""
        var maneuvers: [UInt16: ManeuverEntry] = [:]
    }

    private struct MusicState {
        var active = false
        var playState: PlayState = .stopped
        var title: String = ""
        var artist: String = ""
        var posS: UInt16 = 0
        var durS: UInt16 = 0
        var trackID: UInt32 = 0
        var artworkTransferID: UInt8? = nil
        var coverRGB565: Data? = nil
        var coverTrackID: UInt32 = 0
    }

    private let lock = NSLock()
    private var nav = NavState()
    private var music = MusicState()
    private var navSeq: UInt16 = 0
    private var musicSeq: UInt16 = 0
    private var coverSeq: UInt16 = 0
    private var capsSent = false
    private var navDirty = false
    private var musicDirty = false
    private var coverNextChunk: Int = 6
    private var lastSentCoverTrackID: UInt32 = 0
    private var pendingArtworks: [UInt8: Data] = [:]
    private var pendingClearNav = false
    private var pendingClearMusic = false
    private var pendingClearAll = false
    private var lastNavSentAt: TimeInterval = -10
    private var lastMusicSentAt: TimeInterval = -10

    // Privacy-safe counters only
    private(set) var navRxCount: Int = 0
    private(set) var musicRxCount: Int = 0
    private(set) var coverRxCount: Int = 0

    func reset() {
        lock.withLock {
            let hadAny = nav.active || music.active || capsSent
            nav = NavState()
            music = MusicState()
            capsSent = false
            navDirty = false
            musicDirty = false
            coverNextChunk = Self.coverChunkCount
            lastSentCoverTrackID = 0
            pendingArtworks.removeAll()
            pendingClearNav = false
            pendingClearMusic = false
            pendingClearAll = hadAny
            lastNavSentAt = -10
            lastMusicSentAt = -10
        }
    }

    /// Receives raw JPEG/PNG album artwork bytes from iAP2 File Transfer Session 2.
    func receiveArtwork(_ imageData: Data, transferID: UInt8) {
        guard let rgb565 = Self.renderCoverRGB565(from: imageData) else { return }
        lock.withLock {
            coverRxCount += 1
            if pendingArtworks.count >= 4 { pendingArtworks.removeAll() }
            pendingArtworks[transferID] = rgb565
            if music.active && music.trackID != 0 &&
                music.trackID != lastSentCoverTrackID &&
                (music.artworkTransferID == nil || music.artworkTransferID == transferID) {
                music.coverRGB565 = rgb565
                music.coverTrackID = music.trackID
                coverNextChunk = 0
            }
        }
    }

    func receive(_ message: IAP2Message) {
        switch message.id {
        case 0x5201:
            handleRouteUpdate(message.parameters)
        case 0x5202:
            handleManeuverUpdate(message.parameters)
        case 0x5001:
            handleNowPlayingUpdate(message.parameters)
        default:
            break
        }
    }

    /// Drains any pending caps / state / keepalive / clear packets to be transmitted over UDP 16871.
    func drainPackets(at now: TimeInterval = ProcessInfo.processInfo.systemUptime) -> [Data] {
        lock.withLock {
            var out: [Data] = []
            if pendingClearAll {
                pendingClearAll = false
                out.append(Self.encodeHeader(kind: .clearAll, seq: 0, flags: 0, payload: Data()))
                return out
            }
            if !capsSent && (nav.active || music.active) {
                capsSent = true
                out.append(Self.encodeHeader(kind: .caps, seq: 0, flags: 0x0007, payload: Data()))
            }
            if pendingClearNav {
                pendingClearNav = false
                navDirty = false
                out.append(Self.encodeHeader(kind: .clearNav, seq: 0, flags: 0, payload: Data()))
            } else if nav.active && nav.dir != .none && (navDirty || now - lastNavSentAt >= Self.keepaliveInterval) {
                navDirty = false
                lastNavSentAt = now
                navSeq &+= 1
                if navSeq == 0 { navSeq = 1 }
                out.append(Self.encodeNav(nav, seq: navSeq))
            }
            if pendingClearMusic {
                pendingClearMusic = false
                musicDirty = false
                coverNextChunk = Self.coverChunkCount
                lastSentCoverTrackID = 0
                out.append(Self.encodeHeader(kind: .clearMusic, seq: 0, flags: 0, payload: Data()))
            } else if music.active && music.playState != .stopped {
                if musicDirty || now - lastMusicSentAt >= Self.musicKeepaliveInterval {
                    musicDirty = false
                    lastMusicSentAt = now
                    musicSeq &+= 1
                    if musicSeq == 0 { musicSeq = 1 }
                    out.append(Self.encodeMusic(music, seq: musicSeq))
                }
                if coverNextChunk < Self.coverChunkCount, let rgb565 = music.coverRGB565,
                   music.coverTrackID == music.trackID {
                    if coverNextChunk == 0 { lastSentCoverTrackID = music.trackID }
                    let endIdx = min(coverNextChunk + 3, Self.coverChunkCount)
                    for idx in coverNextChunk..<endIdx {
                        coverSeq &+= 1
                        if coverSeq == 0 { coverSeq = 1 }
                        out.append(Self.encodeCoverChunk(rgb565, trackID: music.trackID, chunkIndex: idx, seq: coverSeq))
                    }
                    coverNextChunk = endIdx
                }
            }
            return out
        }
    }

    static func clearAllPacket() -> Data {
        encodeHeader(kind: .clearAll, seq: 0, flags: 0, payload: Data())
    }

    // MARK: - iAP2 Parsers

    private func handleRouteUpdate(_ params: [IAP2Parameter]) {
        lock.withLock {
            navRxCount += 1
            var routeState: UInt8?
            var activeIndex: UInt16?
            for p in params.prefix(64) {
                let d = p.value
                switch p.id {
                case 1:
                    if d.count == 1 { routeState = d[d.startIndex] }
                case 3:
                    if let s = Self.utf8String(d), !s.isEmpty { nav.currentRoad = s }
                case 6:
                    if let v = Self.beUInt64(d) { nav.remTimeS = UInt32(min(v, UInt64(UInt32.max - 1))) }
                case 7:
                    if let v = Self.beUInt32(d) { nav.remDistM = v }
                case 10:
                    if let v = Self.beUInt32(d) { nav.nextDistM = v }
                case 13:
                    if d.count >= 2 {
                        activeIndex = (UInt16(d[d.startIndex]) << 8) | UInt16(d[d.startIndex + 1])
                    }
                default:
                    break
                }
            }

            if let rs = routeState {
                if rs == 0 {
                    let wasActive = nav.active
                    nav.active = false
                    nav.dir = .none
                    nav.nextDistM = nil
                    nav.remTimeS = nil
                    nav.remDistM = nil
                    nav.road = ""
                    nav.maneuvers.removeAll()
                    if wasActive { pendingClearNav = true }
                    navDirty = false
                    return
                }
                if !nav.active {
                    nav.routeGen &+= 1
                }
                nav.active = true
                if rs == 3 {
                    nav.dir = .arrive
                }
            }

            if let idx = activeIndex {
                nav.stepIdx = idx
                if let m = nav.maneuvers[idx] {
                    if m.dir != .none { nav.dir = m.dir }
                    if !m.road.isEmpty { nav.road = m.road }
                    if nav.nextDistM == nil, let sm = m.stepDistM { nav.nextDistM = sm }
                }
            }
            if nav.road.isEmpty && !nav.currentRoad.isEmpty {
                nav.road = nav.currentRoad
            }
            if nav.active && nav.dir != .none {
                pendingClearNav = false
                navDirty = true
            }
        }
    }

    private func handleManeuverUpdate(_ params: [IAP2Parameter]) {
        lock.withLock {
            navRxCount += 1
            var idx: UInt16?
            var turnType: UInt8?
            var nextRoad: String?
            var instruction: String?
            var stepM: UInt32?

            for p in params.prefix(64) {
                let d = p.value
                switch p.id {
                case 1:
                    if d.count == 2 {
                        idx = (UInt16(d[d.startIndex]) << 8) | UInt16(d[d.startIndex + 1])
                    }
                case 2:
                    instruction = Self.utf8String(d)
                case 3:
                    if d.count == 1 { turnType = d[d.startIndex] }
                case 4:
                    nextRoad = Self.utf8String(d)
                case 5:
                    stepM = Self.beUInt32(d)
                default:
                    break
                }
            }

            let mappedDir = turnType.map(Self.mapTurnType) ?? .none
            let chosenRoad = (nextRoad?.isEmpty == false ? nextRoad! : (instruction ?? ""))
            if let idx {
                var entry = nav.maneuvers[idx] ?? ManeuverEntry()
                if turnType != nil { entry.dir = mappedDir }
                if !chosenRoad.isEmpty { entry.road = chosenRoad }
                if let stepM { entry.stepDistM = stepM }
                if nav.maneuvers.count >= 32 && nav.maneuvers[idx] == nil {
                    nav.maneuvers.removeAll()
                }
                nav.maneuvers[idx] = entry
                if !nav.active && mappedDir != .none {
                    nav.active = true
                    nav.stepIdx = idx
                }
                if idx == nav.stepIdx {
                    if mappedDir != .none { nav.dir = mappedDir }
                    if !chosenRoad.isEmpty { nav.road = chosenRoad }
                    if nav.nextDistM == nil, let stepM { nav.nextDistM = stepM }
                    if nav.active && nav.dir != .none {
                        pendingClearNav = false
                        navDirty = true
                    }
                }
            } else if mappedDir != .none {
                nav.active = true
                nav.dir = mappedDir
                if !chosenRoad.isEmpty { nav.road = chosenRoad }
                if let stepM { nav.nextDistM = stepM }
                pendingClearNav = false
                navDirty = true
            }
        }
    }

    private func handleNowPlayingUpdate(_ params: [IAP2Parameter]) {
        lock.withLock {
            musicRxCount += 1
            var changed = false
            var msgArtworkID: UInt8? = nil
            for p in params.prefix(16) {
                guard p.id == 0 || p.id == 1, p.value.count <= 8192,
                      let group = try? IAP2Parameter.parse(p.value) else { continue }
                for f in group.prefix(48) {
                    switch (p.id, f.id) {
                    case (0, 1):
                        if let s = Self.utf8String(f.value), s != music.title {
                            music.title = s
                            changed = true
                        }
                    case (0, 4):
                        if let ms = Self.beUInt32(f.value) {
                            let sec = UInt16(min(UInt32(UInt16.max), ms / 1000))
                            if sec != music.durS { music.durS = sec; changed = true }
                        }
                    case (0, 12):
                        if let s = Self.utf8String(f.value), s != music.artist {
                            music.artist = s
                            changed = true
                        }
                    case (0, 20):
                        if let tidByte = f.value.first {
                            msgArtworkID = tidByte
                        }
                    case (1, 0):
                        if f.value.count == 1 {
                            let raw = f.value[f.value.startIndex]
                            let next: PlayState
                            switch raw {
                            case 0: next = .stopped
                            case 2: next = .paused
                            default: next = .playing
                            }
                            if next != music.playState { music.playState = next; changed = true }
                        }
                    case (1, 1):
                        if let ms = Self.beUInt32(f.value) {
                            let sec = UInt16(min(UInt32(UInt16.max), ms / 1000))
                            let jump = abs(Int(sec) - Int(music.posS))
                            music.posS = sec
                            if jump >= 4 { changed = true }
                        }
                    default:
                        break
                    }
                }
            }

            if music.playState == .stopped {
                let wasActive = music.active
                music.active = false
                if wasActive { pendingClearMusic = true }
                musicDirty = false
                return
            }

            if !music.title.isEmpty || music.playState == .playing || music.playState == .paused {
                let tid = Self.fnv1a32(music.title + "\0" + music.artist)
                if tid != music.trackID {
                    music.trackID = tid
                    music.artworkTransferID = nil
                    music.coverRGB565 = nil
                    music.coverTrackID = 0
                    coverNextChunk = Self.coverChunkCount
                    changed = true
                }
                if let msgArtworkID { music.artworkTransferID = msgArtworkID }
                if let artID = music.artworkTransferID, let rgb565 = pendingArtworks[artID],
                   music.coverTrackID != tid, lastSentCoverTrackID != tid {
                    music.coverRGB565 = rgb565
                    music.coverTrackID = tid
                    coverNextChunk = 0
                }
                if !music.active { music.active = true; changed = true }
                if changed {
                    pendingClearMusic = false
                    musicDirty = true
                }
            }
        }
    }

    // MARK: - Direction & Binary Encoding (Exact Match to os39_meta.h)

    static func mapTurnType(_ raw: UInt8) -> NavDirection {
        switch raw {
        case 0:
            return .none
        case 1, 18, 43:
            return .left
        case 2, 19, 44:
            return .right
        case 3, 5, 10, 12, 41:
            return .straight
        case 4, 20, 48, 49:
            return .uturn
        case 6, 7, 27...40, 46, 47:
            return .roundabout
        case 8, 9, 21...26:
            return .ramp
        case 11, 13, 16, 17:
            return .arrive
        case 14, 42, 50:
            return .slightLeft
        case 15, 45, 51:
            return .slightRight
        default:
            return .none
        }
    }

    private static func encodeHeader(kind: PacketKind, seq: UInt16, flags: UInt16, payload: Data) -> Data {
        var out = Data(capacity: 12 + payload.count)
        out.append(contentsOf: magic)
        out.append(version)
        out.append(kind.rawValue)
        putLE16(&out, seq)
        putLE16(&out, flags)
        putLE16(&out, UInt16(payload.count))
        out.append(payload)
        return out
    }

    private static func encodeNav(_ state: NavState, seq: UInt16) -> Data {
        var flags: UInt16 = 0
        let ndist: UInt32
        if let v = state.nextDistM { flags |= 1; ndist = v } else { ndist = 0xFFFF_FFFF }
        let rtime: UInt32
        if let v = state.remTimeS { flags |= 2; rtime = v } else { rtime = 0xFFFF_FFFF }
        let rdist: UInt32
        if let v = state.remDistM { flags |= 4; rdist = v } else { rdist = 0xFFFF_FFFF }

        let roadBytes = truncateUTF8(state.road, maxBytes: 31)
        var payload = Data(capacity: 17 + roadBytes.count)
        payload.append(state.dir.rawValue)
        payload.append(state.routeGen)
        putLE16(&payload, state.stepIdx)
        putLE32(&payload, ndist)
        putLE32(&payload, rtime)
        putLE32(&payload, rdist)
        payload.append(UInt8(roadBytes.count))
        payload.append(roadBytes)
        return encodeHeader(kind: .nav, seq: seq, flags: flags, payload: payload)
    }

    private static func encodeMusic(_ state: MusicState, seq: UInt16) -> Data {
        let titleBytes = truncateUTF8(state.title, maxBytes: 31)
        let artistBytes = truncateUTF8(state.artist, maxBytes: 23)
        var payload = Data(capacity: 11 + titleBytes.count + artistBytes.count)
        payload.append(state.playState.rawValue)
        putLE32(&payload, state.trackID)
        putLE16(&payload, state.posS)
        putLE16(&payload, state.durS)
        payload.append(UInt8(titleBytes.count))
        payload.append(UInt8(artistBytes.count))
        payload.append(titleBytes)
        payload.append(artistBytes)
        return encodeHeader(kind: .music, seq: seq, flags: 0, payload: payload)
    }

    private static func encodeCoverChunk(_ rgb565: Data, trackID: UInt32, chunkIndex: Int, seq: UInt16) -> Data {
        let offset = chunkIndex * coverChunkBytes
        let end = min(offset + coverChunkBytes, rgb565.count)
        let slice = rgb565[offset..<end]
        var payload = Data(capacity: 8 + slice.count)
        putLE32(&payload, trackID)
        payload.append(UInt8(chunkIndex))
        payload.append(UInt8(coverChunkCount))
        putLE16(&payload, UInt16(offset))
        payload.append(slice)
        return encodeHeader(kind: .cover, seq: seq, flags: 0, payload: payload)
    }

    /// Downscales arbitrary JPEG/PNG artwork to 51x51 RGB565 LE with 7px rounded corners over #0E151E.
    static func renderCoverRGB565(from imageData: Data) -> Data? {
        guard let uiImage = UIImage(data: imageData), let cgImage = uiImage.cgImage else { return nil }
        let w = coverWidth
        let h = coverHeight
        var rgba = [UInt8](repeating: 0, count: w * h * 4)
        let cs = CGColorSpaceCreateDeviceRGB()
        let bitmapInfo = CGImageAlphaInfo.premultipliedLast.rawValue | CGBitmapInfo.byteOrder32Big.rawValue
        guard let ctx = CGContext(data: &rgba, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: cs, bitmapInfo: bitmapInfo) else {
            return nil
        }
        // Fill dark card backdrop #0E151E behind rounded corners
        ctx.setFillColor(red: 14.0 / 255.0, green: 21.0 / 255.0, blue: 30.0 / 255.0, alpha: 1.0)
        ctx.fill(CGRect(x: 0, y: 0, width: w, height: h))
        let clipPath = CGPath(roundedRect: CGRect(x: 0, y: 0, width: w, height: h), cornerWidth: 7, cornerHeight: 7, transform: nil)
        ctx.addPath(clipPath)
        ctx.clip()
        ctx.interpolationQuality = .high
        // Aspect-fill center crop
        let srcW = CGFloat(cgImage.width)
        let srcH = CGFloat(cgImage.height)
        let scale = max(CGFloat(w) / max(srcW, 1), CGFloat(h) / max(srcH, 1))
        let drawW = srcW * scale
        let drawH = srcH * scale
        ctx.draw(cgImage, in: CGRect(x: (CGFloat(w) - drawW) * 0.5, y: (CGFloat(h) - drawH) * 0.5, width: drawW, height: drawH))

        var out = Data(count: coverBytes)
        out.withUnsafeMutableBytes { rawBuf in
            let dst = rawBuf.bindMemory(to: UInt8.self)
            for i in 0..<(w * h) {
                let r = UInt16(rgba[i * 4]) >> 3
                let g = UInt16(rgba[i * 4 + 1]) >> 2
                let b = UInt16(rgba[i * 4 + 2]) >> 3
                let px: UInt16 = (r << 11) | (g << 5) | b
                dst[i * 2] = UInt8(truncatingIfNeeded: px)
                dst[i * 2 + 1] = UInt8(truncatingIfNeeded: px >> 8)
            }
        }
        return out
    }

    private static func putLE16(_ out: inout Data, _ v: UInt16) {
        out.append(UInt8(truncatingIfNeeded: v))
        out.append(UInt8(truncatingIfNeeded: v >> 8))
    }

    private static func putLE32(_ out: inout Data, _ v: UInt32) {
        out.append(UInt8(truncatingIfNeeded: v))
        out.append(UInt8(truncatingIfNeeded: v >> 8))
        out.append(UInt8(truncatingIfNeeded: v >> 16))
        out.append(UInt8(truncatingIfNeeded: v >> 24))
    }

    private static func beUInt32(_ d: Data) -> UInt32? {
        guard d.count == 4 else { return nil }
        return d.reduce(UInt32(0)) { ($0 << 8) | UInt32($1) }
    }

    private static func beUInt64(_ d: Data) -> UInt64? {
        guard d.count == 8 else { return nil }
        return d.reduce(UInt64(0)) { ($0 << 8) | UInt64($1) }
    }

    private static func utf8String(_ d: Data) -> String? {
        String(data: d.prefix(while: { $0 != 0 }), encoding: .utf8)
    }

    static func truncateUTF8(_ s: String, maxBytes: Int) -> Data {
        let raw = Data(s.utf8)
        guard raw.count > maxBytes else { return raw }
        var n = maxBytes
        while n > 0 && (raw[n] & 0xC0) == 0x80 { n -= 1 }
        return raw.prefix(n)
    }

    private static func fnv1a32(_ s: String) -> UInt32 {
        var h: UInt32 = 2166136261
        for b in s.utf8 {
            h ^= UInt32(b)
            h = h &* 16777619
        }
        return h == 0 ? 1 : h
    }
}
