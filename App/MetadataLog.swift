import Foundation
import UIKit

// Only semantic fields and sizes leave this parser. Never serialize transport payloads.
enum MetadataSummary {
    static func fields(_ message: IAP2Message) -> [String:String] {
        var result = [String:String]()
        func number(_ name: String, _ data: Data, _ bytes: Int) {
            result[name] = data.count == bytes ? String(data.reduce(UInt64(0)) { ($0 << 8) | UInt64($1) }) : "invalid"
        }
        func label(_ name: String, _ data: Data) {
            guard let s = String(data: data.prefix(while: { $0 != 0 }), encoding: .utf8) else {
                result[name] = "invalid"; return
            }
            result[name] = s.isEmpty ? "empty" : "present"
            if name == "source" || name == "player" {
                let lower = s.lowercased()
                if s.contains("高德") || lower.contains("amap") || lower.contains("autonavi") { result[name] = "amap" }
                else if ["apple maps","地图","maps"].contains(lower) { result[name] = "maps_label" }
                else if ["apple music","音乐","music"].contains(lower) { result[name] = "music_label" }
            }
            if name == "instruction" {
                result["signal_word"] = ["红绿灯","红灯","绿灯","信号灯","traffic light"].contains(where: { s.lowercased().contains($0) }) ? "yes" : "no"
                result["seconds_word"] = s.contains("秒") ? "yes" : "no"
            }
        }
        func shape(_ list: [IAP2Parameter]) -> String {
            list.prefix(48).map { "\($0.id):\($0.value.count)" }.joined(separator: ",")
        }
        result["fields"] = shape(message.parameters)
        for p in message.parameters.prefix(64) {
            let d = p.value
            switch (message.id,p.id) {
            case (0x5201,1): number("route_state",d,1)
            case (0x5201,2): number("maneuver_state",d,1)
            case (0x5201,3): label("road",d)
            case (0x5201,4): label("destination",d)
            case (0x5201,5): result["eta"] = d.count == 8 ? "present" : "invalid"
            case (0x5201,6): number("remaining_s",d,8)
            case (0x5201,7): number("remaining_m",d,4)
            case (0x5201,10): number("next_m",d,4)
            case (0x5201,13):
                result["current_indices"] = stride(from: 0, to: min(16,d.count/2*2), by: 2).map {
                    String(Int(d[d.startIndex+$0])*256 + Int(d[d.startIndex+$0+1]))
                }.joined(separator: ",")
            case (0x5201,19): label("source",d)
            case (0x5201,20): number("supports_guidance",d,1)
            case (0x5202,1): number("index",d,2)
            case (0x5202,2): label("instruction",d)
            case (0x5202,3): number("turn_type",d,1)
            case (0x5202,4): label("next_road",d)
            case (0x5202,5): number("step_m",d,4)
            case (0x5001,0),(0x5001,1):
                guard d.count <= 8192, let group = try? IAP2Parameter.parse(d) else { result["group_error"]="invalid_or_large"; continue }
                result["group\(p.id)"] = shape(group)
                for f in group.prefix(48) {
                    switch (p.id,f.id) {
                    case (0,1): label("title",f.value)
                    case (0,4): number("duration_ms",f.value,4)
                    case (0,6): label("album",f.value)
                    case (0,12): label("artist",f.value)
                    case (1,0): number("playback",f.value,1)
                    case (1,1): number("elapsed_ms",f.value,4)
                    case (1,7): label("player",f.value)
                    default: break
                    }
                }
            default: break
            }
        }
        return result
    }
}

// SameDeviceProbe and the menu both run on the main queue. Disk operations are serialized.
final class MetadataLog {
    static let shared = MetadataLog()
    private(set) var run: UUID?
    private var started = 0.0
    private var counts = [String:Int]()
    private var seen = Set<String>()
    private var status = "尚未开始"
    private var videoFailed = false
    func videoError() {
        guard run != nil, !videoFailed else { return }
        videoFailed = true
        event("surface_error")
    }
    private let io = DispatchQueue(label: "carplay.metadata.log", qos: .utility)
    private let folder = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("MetadataProbe")
    private var current: URL { folder.appendingPathComponent("current.jsonl") }
    private var older: URL { folder.appendingPathComponent("previous.jsonl") }
    private var failed = false

    func receive(_ message: IAP2Message) {
        let names: [UInt16:String] = [0x5201:"route",0x5202:"turn",0x5001:"music"]
        guard let name = names[message.id], run != nil else { return }
        let fields = MetadataSummary.fields(message)
        seen.formUnion(fields.filter { $0.value == "present" || $0.value == "amap" }.keys)
        counts[name,default:0] += 1
        event(name, fields)
    }

    func event(_ name: String, _ extra: [String:String] = [:]) {
        guard run != nil else { return }
        if !["music","route","turn"].contains(name) { status = name }
        var row = extra
        row["event"] = name
        row["ms"] = String(Int((ProcessInfo.processInfo.systemUptime-started)*1000))
        io.async { [self, row] in
            do {
                var line = try JSONSerialization.data(withJSONObject: row)
                line.append(10)
                let fm = FileManager.default
                try fm.createDirectory(at: folder, withIntermediateDirectories: true)
                if fm.fileExists(atPath: current.path) {
                    let file = try FileHandle(forWritingTo: current)
                    defer { try? file.close() }
                    if try file.seekToEnd() + UInt64(line.count) <= 1048576 {
                        try file.write(contentsOf: line)
                        return
                    }
                    if fm.fileExists(atPath: older.path) { try fm.removeItem(at: older) }
                    try fm.moveItem(at: current, to: older)
                }
                try line.write(to: current, options: [.atomic,.completeFileProtectionUntilFirstUserAuthentication])
            } catch { failed = true }
        }
    }

    private func begin() {
        io.async { [self] in
            failed = false
            for url in [current,older] where FileManager.default.fileExists(atPath: url.path) {
                do { try FileManager.default.removeItem(at: url) } catch { failed = true }
            }
        }
        started = ProcessInfo.processInfo.systemUptime
        run = UUID(); counts.removeAll(); seen.removeAll(); videoFailed = false
        event("local_test_start", ["version":"1.2.0-67","ios":UIDevice.current.systemVersion,"ocr":"off"])
    }

    @MainActor func menu(_ host: UIViewController, coordinator: ProjectionSessionCoordinator,
              configure: @escaping () -> Void, start: @escaping () -> Void) {
        let idle = !coordinator.running && !coordinator.waitingForNetwork
        let local = coordinator.running && coordinator.activeNinebotTarget == nil
        let preset = WiFiPresetStore.selected()?.ssid ?? "尚未配置"
        let active = run != nil
        let summary = "导航 \(counts["route",default:0]) · 路口 \(counts["turn",default:0]) · 音乐 \(counts["music",default:0])\n\(seen.sorted().joined(separator:" "))\n\(status)"
        let help = idle ? "无需车辆。请连接家中 Wi-Fi，检查所选配置是否匹配。\n当前配置  \(preset)\n新采集会覆盖上次日志。仅记录字段状态、距离、时间及类型，不记录画面、歌名和地点。" : (local ? "当前仅使用 iPhone，不向仪表投屏。" : "请先停止九号投屏，再启动本机测试。")
        let alert = UIAlertController(title: active ? "导航与音乐采集" : "本机 CarPlay 测试", message: summary + "\n\n" + help, preferredStyle: .alert)
        if idle {
            alert.addAction(UIAlertAction(title: "配置 CarPlay Wi-Fi", style: .default) { _ in configure() })
            alert.addAction(UIAlertAction(title: active ? "继续采集并重连" : "启动本机并采集", style: .default) { [self] _ in
                guard !coordinator.running, !coordinator.waitingForNetwork else { return }
                if run == nil { begin() }
                start()
            })
            if !active {
                alert.addAction(UIAlertAction(title: "普通本机模式（不采集）", style: .default) { _ in
                    guard !coordinator.running, !coordinator.waitingForNetwork else { return }
                    start()
                })
            }
        }
        if active {
            alert.addAction(UIAlertAction(title: "结束采集并导出", style: .default) { [self] _ in
                if coordinator.running && coordinator.activeNinebotTarget == nil { coordinator.stop() }
                event("end",counts.mapValues { String($0) }); run = nil
                export(host)
            })
        }
        if active {
            for (title,key) in [("标记高德导航","amap"),("标记红绿灯出现","signal"),("标记苹果地图对照","maps"),("标记 Apple Music","apple_music")] {
                alert.addAction(UIAlertAction(title: title, style: .default) { [self] _ in event("user_mark_"+key) })
            }
        } else {
            alert.addAction(UIAlertAction(title:"导出上次日志", style:.default) { [self] _ in export(host) })
        }
        alert.addAction(UIAlertAction(title:"关闭",style:.cancel))
        host.present(alert,animated:true)
    }

    private func export(_ host: UIViewController) {
        io.async { [self] in
            let url = FileManager.default.temporaryDirectory.appendingPathComponent("CarPlay-1.2.0-\(UUID().uuidString.prefix(8)).jsonl")
            do {
                var data = Data()
                if FileManager.default.fileExists(atPath: older.path) { data = try Data(contentsOf: older) }
                data.append(try Data(contentsOf: current))
                if failed { data.append(Data("{\"event\":\"write_error\"}\n".utf8)) }
                try data.write(to:url,options:.atomic)
                DispatchQueue.main.async {
                    let share = UIActivityViewController(activityItems:[url],applicationActivities:nil)
                    share.popoverPresentationController?.sourceView = host.view
                    share.completionWithItemsHandler = { _,_,_,_ in try? FileManager.default.removeItem(at:url) }
                    host.present(share,animated:true)
                }
            } catch {
                DispatchQueue.main.async {
                    let alert = UIAlertController(title:"未能导出",message:"请检查是否已开始采集及手机剩余空间。",preferredStyle:.alert)
                    alert.addAction(UIAlertAction(title:"好",style:.default))
                    host.present(alert,animated:true)
                }
            }
        }
    }
}
