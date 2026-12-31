import Foundation

/// Main-queue session for the direct accessory transport.
final class SameDeviceProbe {
    private let transport = DirectAccessoryTransport()
    private var parser = IAP2Parser()
    private var generation = UUID()
    private var active = false
    private var recording: UUID?
    private var forwardingToVehicle = false
    private var subscribed = false
    private func subscribeIfReady() {
        let logging = recording != nil && recording == MetadataLog.shared.run
        guard active, authenticated, identified, !subscribed, (logging || forwardingToVehicle) else { return }
        subscribed = true
        do {
            for request in try AccessoryMessages.metadataSubscriptions() {
                let kind = request.id == 0x5200 ? "route" : "music"
                do {
                    try send(request)
                    if logging { MetadataLog.shared.event(kind + "_sent") }
                } catch {
                    if logging { MetadataLog.shared.event(kind + "_send_failed") }
                }
            }
        } catch {
            if logging { MetadataLog.shared.event("encode_failed") }
        }
    }
    private var linked = false
    private var authenticated = false
    private var identified = false
    private var sequence: UInt8 = 0x10
    private var acknowledgement: UInt8 = 0
    private var lastPayloadSequence: UInt8?
    private var session: UInt8 = 1
    private var fileTransferSession: UInt8?
    private var ftBuffers: [UInt8: Data] = [:]
    private var ftSizes: [UInt8: Int] = [:]
    private var ftVersion: UInt8 = 0
    private var identity: AccessoryIdentity?
    private var configuration: ReceiverConfiguration?
    private var messageBytes = Data()
    private var requested = false
    private var controlConnected = false
    private var expectsLocalControl = true
    var onLog: ((String) -> Void)?
    var onFinished: ((String) -> Void)?
    var onStage: ((String) -> Void)?

    func start(configuration: ReceiverConfiguration, identity: AccessoryIdentity, expectsLocalControl: Bool = true) {
        stop(); active = true; self.identity = identity; self.configuration = configuration
        self.expectsLocalControl = expectsLocalControl
        recording = configuration.ninebotAddress == nil ? MetadataLog.shared.run : nil
        forwardingToVehicle = configuration.ninebotAddress != nil
        if forwardingToVehicle { Os39MetadataBridge.shared.onLog = onLog; Os39MetadataBridge.shared.reset() }
        if recording != nil { MetadataLog.shared.event("session_start") }
        let run = generation
        transport.onData = { [weak self] data in self?.receive(data) }
        do {
            // Use transport type 2 for a Wi-Fi accessory connection.
            try transport.start(withIdentifier: configuration.deviceID, transportType: 2)
            stage(CWL("已创建本机配件端点（传输类型 2），正在建立 iAP2"))
            try transport.send(IAP2Packet.presence)
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.1) { [weak self] in
                guard let self, self.active, self.generation == run else { return }
                do {
                    let syn = IAP2Packet(control: 0x80, sequence: self.sequence, acknowledgement: 0, session: 0,
                        payload: Data([1, 5, 8, 0, 7, 0xd0, 0, 0xfa, 3, 3, 1, 0, 1, 2, 1, 2]))
                    try self.transport.send(syn.encoded())
                } catch { self.finish(CWL("本机传输写入失败：{1}", [String(describing: error.localizedDescription)])) }
            }
            DispatchQueue.main.asyncAfter(deadline: .now() + 20) { [weak self] in
                guard let self, self.active, self.generation == run, !self.requested else { return }
                self.finish(CWL("会话启动超时（链路={1}，认证={2}，识别={3}）", [String(describing: self.linked), String(describing: self.authenticated), String(describing: self.identified)]))
            }
            DispatchQueue.main.asyncAfter(deadline: .now() + 45) { [weak self] in
                guard let self, self.active, self.generation == run, self.expectsLocalControl, !self.controlConnected else { return }
                self.finish(CWL("未收到 CarPlay 控制连接，请检查 Wi-Fi 名称和密码后重试。兼容信道通常可保持默认值。"))
            }
        } catch { finish(CWL("本机传输失败：{1}", [String(describing: error.localizedDescription)])) }
    }
    func stop() {
        if active, recording == MetadataLog.shared.run { MetadataLog.shared.event("session_stop") }
        if forwardingToVehicle { Os39MetadataBridge.shared.reset() }
        recording = nil; forwardingToVehicle = false; subscribed = false
        active = false; generation = UUID(); transport.stop(); transport.onData = nil; parser = IAP2Parser()
        identity = nil; configuration = nil; messageBytes = Data(); ftBuffers.removeAll(); ftSizes.removeAll(); ftVersion = 0; sequence = 0x10; acknowledgement = 0
        session = 1; fileTransferSession = nil; lastPayloadSequence = nil; linked = false; authenticated = false; identified = false; requested = false; controlConnected = false
    }
    func didConnectControl() {
        guard active else { return }
        controlConnected = true
        if recording == MetadataLog.shared.run { MetadataLog.shared.event("control_connected") }
        stage(CWL("CarPlay 控制连接已建立，正在协商会话"))
    }
    private func requestSession(_ configuration: ReceiverConfiguration) throws {
        let wifi = try AccessoryMessages.WiFi(ssid: configuration.ssid, password: configuration.password, channel: configuration.wifiChannel)
        try send(AccessoryMessages.startSession(address: configuration.address, port: configuration.port,
            deviceID: configuration.deviceID, wifi: wifi))
    }
    private func stage(_ message: String) { onLog?(message); onStage?(message) }
    private func finish(_ message: String) {
        if recording != nil, recording == MetadataLog.shared.run {
            MetadataLog.shared.event(!linked ? "link_failed" : !authenticated ? "auth_failed" : !identified ? "identify_failed" : !controlConnected ? "control_failed" : "session_failed")
        }
        onLog?(message); stop(); onFinished?(message) }
    private func ack() throws {
        try transport.send(IAP2Packet(control: 0x40, sequence: sequence, acknowledgement: acknowledgement, session: 0).encoded())
    }
    private func send(_ message: IAP2Message) throws {
        sequence &+= 1
        try transport.send(IAP2Packet(control: 0x40, sequence: sequence, acknowledgement: acknowledgement,
            session: session, payload: message.encoded()).encoded())
        onLog?(String(format: CWL("发送 iAP2 消息 0x%04X"), message.id))
    }
    private func sendFileTransfer(_ payload: Data) throws {
        guard let ftSession = fileTransferSession else { return }
        sequence &+= 1
        try transport.send(IAP2Packet(control: 0x40, sequence: sequence, acknowledgement: acknowledgement,
            session: ftSession, payload: payload).encoded())
    }
    private func handleFileTransfer(_ payload: Data) throws {
        guard payload.count >= 2 else { return }
        let ftID = payload[payload.startIndex]
        let ftType = payload[payload.startIndex + 1]
        func discard() {
            ftBuffers.removeValue(forKey: ftID)
            ftSizes.removeValue(forKey: ftID)
        }
        func cancel() throws {
            discard()
            try sendFileTransfer(Data([ftID, 2]))
        }
        switch ftType & 0x0f {
        case 4:
            discard()
            guard payload.count >= 10, ftBuffers.count < 4 else { return try cancel() }
            if ftVersion >= 2 {
                guard payload.count >= 12, payload[payload.startIndex+10] == 0,
                      payload[payload.startIndex+11] == 2 else { return try cancel() }
            }
            let size = payload.dropFirst(2).prefix(8).reduce(UInt64(0)) { ($0 << 8) | UInt64($1) }
            guard size <= 4 * 1024 * 1024 else { return try cancel() }
            try sendFileTransfer(Data([ftID, 1]))
            if size == 0 { return try sendFileTransfer(Data([ftID, 5])) }
            ftSizes[ftID] = Int(size)
            ftBuffers[ftID] = Data(capacity: Int(size))
            onLog?("[FT] artwork setup id=\(ftID) bytes=\(size)")
        case 2, 6:
            discard()
        case 0:
            guard let size = ftSizes[ftID], let count = ftBuffers[ftID]?.count else { return }
            guard payload.count - 2 <= size - count else { return try cancel() }
            ftBuffers[ftID]?.append(contentsOf: payload.dropFirst(2))
            guard ftType & 0x40 != 0 else { return }
            guard let data = ftBuffers[ftID], data.count == size else { return try cancel() }
            discard()
            try sendFileTransfer(Data([ftID, 5]))
            if forwardingToVehicle {
                onLog?("[FT] artwork complete id=\(ftID) bytes=\(size)")
                Os39MetadataBridge.shared.receiveArtwork(data, transferID: ftID)
            }
        default: break
        }
    }
    private func receive(_ data: Data) {
        guard active else { return }
        do {
            for event in try parser.append(data) {
                switch event {
                case .presence: onLog?(CWL("本机 iOS 服务已响应 iAP2 在线探测"))
                case .packet(let packet):
                    acknowledgement = packet.sequence
                    if packet.control & 0x20 != 0 { throw ProtocolError.malformed(CWL("iOS 重置了 iAP2 链路")) }
                    if packet.control & 0x80 != 0 {
                        guard packet.payload.count >= 13 else { throw ProtocolError.malformed(CWL("iAP2 SYN 长度不足")) }
                        session = packet.payload[packet.payload.startIndex + 10]
                        fileTransferSession = nil
                        var off = 10
                        while off + 2 < packet.payload.count {
                            let sid = packet.payload[packet.payload.startIndex + off]
                            let stype = packet.payload[packet.payload.startIndex + off + 1]
                            if stype == 0 { session = sid }
                            else if stype == 1 {
                                fileTransferSession = sid
                                ftVersion = packet.payload[packet.payload.startIndex + off + 2]
                                onLog?("[FT] negotiated v\(ftVersion)")
                            }
                            off += 3
                        }
                        linked = true; try ack(); stage(CWL("本机 iAP2 链路已连接，正在等待配件认证"))
                        continue
                    }
                    guard linked, !packet.payload.isEmpty else { continue }
                    if let ftSession = fileTransferSession, packet.session == ftSession {
                        try ack()
                        if lastPayloadSequence == packet.sequence { continue }
                        lastPayloadSequence = packet.sequence
                        try handleFileTransfer(packet.payload)
                        continue
                    }
                    guard packet.session == session else { continue }
                    try ack()
                    if lastPayloadSequence == packet.sequence { continue }
                    lastPayloadSequence = packet.sequence
                    guard messageBytes.count + packet.payload.count <= 65535 else { throw ProtocolError.limitExceeded(CWL("iAP2 控制消息重组")) }
                    messageBytes.append(packet.payload)
                    while messageBytes.count >= 6 {
                        let count = Int(messageBytes[messageBytes.startIndex + 2]) * 256 + Int(messageBytes[messageBytes.startIndex + 3])
                        guard count >= 6 else { throw ProtocolError.malformed(CWL("控制消息长度")) }
                        guard messageBytes.count >= count else { break }
                        let message = try IAP2Message.parse(Data(messageBytes.prefix(count)))
                        messageBytes = Data(messageBytes.dropFirst(count))
                        try handle(message)
                        if !active { return }
                    }
                }
            }
        } catch { finish(CWL("本机配件会话失败：{1}", [String(describing: error.localizedDescription)])) }
    }
    private func handle(_ message: IAP2Message) throws {
        guard let identity, let configuration else { return }
        let logging = recording != nil && recording == MetadataLog.shared.run
        let wantsMetadata = logging || forwardingToVehicle
        if [0x5001,0x5201,0x5202].contains(message.id) {
            if subscribed, authenticated, identified {
                if logging { MetadataLog.shared.receive(message) }
                if forwardingToVehicle { Os39MetadataBridge.shared.receive(message) }
            }
            return
        }
        if logging, [0xaa04,0xaa05,0x1d00,0x1d02,0x1d03,0x4300].contains(message.id) {
            MetadataLog.shared.event(String(format: "rx_%04X", message.id))
        }
        onLog?(String(format: CWL("收到 iAP2 消息 0x%04X"), message.id))
        switch message.id {
        case 0xaa00:
            try send(IAP2Message(id: 0xaa01, parameters: [IAP2Parameter(id: 0, value: identity.certificateChain)]))
        case 0xaa02:
            guard let challenge = message.parameters.first(where: { $0.id == 0 })?.value else { throw ProtocolError.malformed(CWL("缺少认证挑战")) }
            try send(IAP2Message(id: 0xaa03, parameters: [IAP2Parameter(id: 0, value: identity.sign(challenge: challenge))]))
        case 0xaa04: finish(CWL("iOS 拒绝了配件认证（0xAA04）"))
        case 0xaa05: authenticated = true; subscribeIfReady(); stage(CWL("iOS 已接受配件认证"))
        case 0x1d00: try send(AccessoryMessages.identification(name: configuration.name, deviceID: configuration.deviceID, metadata: wantsMetadata))
        case 0x1d02: identified = true; subscribeIfReady(); stage(CWL("iOS 已接受配件识别，正在等待 CarPlay 可用通知"))
        case 0x1d03:
            let rejected = message.parameters.map { String($0.id) }.joined(separator: ",")
            finish(CWL("iOS 拒绝了配件识别（0x1D03）：{1}", [String(describing: rejected)]))
        case 0x4300:
            guard authenticated, identified else { throw ProtocolError.malformed(CWL("认证或识别完成前收到 CarPlay 可用通知")) }
            for group in message.parameters {
                let nested = try IAP2Parameter.parse(group.value)
                if let value = nested.first(where: { $0.id == 0 })?.value.first {
                    onLog?(CWL("CarPlay 可用传输 {1}：{2}", [String(describing: group.id), String(describing: value)]))
                }
            }
            if controlConnected || (!expectsLocalControl && requested) { return }
            try requestSession(configuration)
            if !requested && expectsLocalControl {
                let run = generation
                for delay in [3.0, 6.0, 9.0] {
                    DispatchQueue.main.asyncAfter(deadline: .now() + delay) { [weak self] in
                        guard let self, self.active, self.generation == run, !self.controlConnected else { return }
                        do { try self.requestSession(configuration) }
                        catch { self.finish(CWL("会话重试失败：{1}", [String(describing: error)])) }
                    }
                }
            }
            requested = true
            stage(expectsLocalControl
                ? CWL("已请求在 {1}:{2} 启动 CarPlay，会话正在等待 TCP 连接", [String(describing: configuration.address), String(describing: configuration.port)])
                : CWL("已向 {1}（{2}:{3}）请求 CarPlay。请保持此 App 运行并查看 iPad 画面。", [String(describing: configuration.name), String(describing: configuration.address), String(describing: configuration.port)]))
        default: onLog?(String(format: CWL("未处理的配件消息 0x%04X"), message.id))
        }
    }
}
