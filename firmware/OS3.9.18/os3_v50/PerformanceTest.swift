import Foundation
@main struct PerformanceTest {
    static func main() throws {
        let b = try Data(contentsOf: URL(fileURLWithPath: "synthetic-perf.bin"))
        let store = AsukaPerformance.shared
        precondition(AsukaPerformance.valid(b))
        for n in 0..<272 { precondition(!AsukaPerformance.valid(Data(b.prefix(n)))) }
        for j in [0,1,2,3,8,11,12,13,14,15,28,29,30,31] {
            var bad = b
            bad[j] = 255
            precondition(!AsukaPerformance.valid(bad))
        }
        let t = ProcessInfo.processInfo.systemUptime
        store.receive(b, at:t)
        precondition(store.summary().contains("20.0/10.0") && store.summary().contains("30%"))
        var older = b
        let p = 16 + ((Int(b[13])+15)%16)*16
        older[p+3] &-= 1
        older[p+12] = 99
        store.receive(older, at:t+0.1)
        precondition(!store.summary().contains("99%"))
        store.reset()
        precondition(!store.summary().contains("30%"))
        var ring=b
        ring[30]=60
        precondition(AsukaPerformance.valid(ring))
        store.receive(ring,at:t)
        var diag=Data(repeating:0,count:32)
        diag[0..<12]=b[0..<12]
        diag[3]=7
        diag[12]=3
        diag[19]=10
        diag[20]=30
        diag[21]=26
        diag[22]=1
        diag[23]=2
        diag[24]=1
        diag[26]=4
        diag[28]=12
        diag[30]=232
        diag[31]=3
        for n in 0..<32 { store.receive(Data(diag.prefix(n)),at:t) }
        precondition(!store.summary().contains("黑带暂缓"))
        store.receive(diag,at:t)
        precondition(store.summary().contains("提交 26.0") && store.summary().contains("黑带暂缓 2"))
        precondition(store.summary().contains("复制 4 ms") && store.summary().contains("界面 12 ms"))
        diag[19]=8
        diag[21]=11
        store.receive(diag,at:t)
        precondition(store.summary().contains("提交 26.0"))
        diag[19]=11
        diag[21]=31
        store.receive(diag,at:t)
        precondition(store.summary().contains("提交 26.0"))
        store.reset()
        store.receive(ring,at:t)
        precondition(!store.summary().contains("黑带暂缓"))
        print("PASS V11 projection counters and 60 Hz compatibility")
        print("PASS firmware C to production Swift, truncated and invalid inputs, reorder, reset")
    }
}
