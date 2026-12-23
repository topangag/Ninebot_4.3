import Foundation
@main struct VoltageTest {
    static func main() {
        func sample(_ raw: UInt16) -> Data { Data([UInt8(truncatingIfNeeded: raw), UInt8(raw >> 8)]) }
        var s = N3VoltageSource()
        for i in 0...2 { precondition(s.next(Double(i)) == (1,177)) }
        precondition(s.next(3) == (1,178))
        _ = s.accept(board:1,index:178,payload:sample(1024),now:3.1)
        for i in 4...6 {
            precondition(s.next(Double(i)) == (5,26))
            precondition(s.accept(board:5,index:26,payload:sample(7200),now:Double(i)+0.1) == nil)
        }
        precondition(s.next(7) == (5,26))
        precondition(s.accept(board:7,index:26,payload:sample(7220),now:7.1) == nil)
        precondition(s.accept(board:5,index:26,payload:sample(7210),now:7.2) == 7210)
        precondition(s.next(8) == (5,26))
        precondition(s.accept(board:5,index:26,payload:sample(8400),now:8.2) == nil)
        _ = s.next(9)
        precondition(s.next(10) == (1,177))
        precondition(s.accept(board:1,index:177,payload:sample(7931),now:10.1) == 7931)
        precondition(s.next(11) == (1,177))
        var multi=N3VoltageSource()
        for i in 0...3 { _ = multi.next(Double(i)) }
        _ = multi.accept(board:1,index:178,payload:sample(768),now:3.1)
        precondition(multi.next(4) == (1,177))
        let store = NinebotTelemetryStore.shared
        store.acceptBMSVoltage(7210, now: 3)
        precondition(store.current.freshVoltage(at:4)==7210 && store.current.updatedAt==0)
        precondition(store.current.freshVoltage(at:6)==nil)
        store.clearVoltage()
        precondition(store.current.freshVoltage(at:4)==nil)
        print("PASS Swift DIS / single bay qualification / nominal / multiple bays / expiry / disconnect")
    }
}
