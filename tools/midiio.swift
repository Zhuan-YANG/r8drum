// midiio: send and watch MIDI from the command line (CoreMIDI).
//   midiio list
//   midiio mon  <port name> <seconds>                  print what arrives, with times in ms
//   midiio send <port name> <gap ms> <hex bytes> ...   each argument one message, e.g. 903C64 803C00
//   midiio clock <port name> <bpm> <seconds>           Start, 24 clocks per beat, Stop
import CoreMIDI
import Foundation
func fail(_ s: String) -> Never { FileHandle.standardError.write((s + "\n").data(using: .utf8)!); exit(1) }
func name(_ e: MIDIEndpointRef) -> String { var s: Unmanaged<CFString>?; MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s); return (s?.takeRetainedValue() as String?) ?? "?" }
let a = CommandLine.arguments
let src = (0..<MIDIGetNumberOfSources()).map { MIDIGetSource($0) }, dst = (0..<MIDIGetNumberOfDestinations()).map { MIDIGetDestination($0) }
if a.count == 2 && a[1] == "list" { src.forEach { print("from\t\(name($0))") }; dst.forEach { print("to\t\(name($0))") }; exit(0) }
guard a.count >= 4 else { fail("usage: midiio list | mon <port> <s> | send <port> <gap ms> <hex>... | clock <port> <bpm> <s>") }
var client = MIDIClientRef(); MIDIClientCreate("midiio" as CFString, nil, nil, &client)
var tb = mach_timebase_info_data_t(); mach_timebase_info(&tb)
func ticks(_ s: Double) -> UInt64 { UInt64(s * 1e9 * Double(tb.denom) / Double(tb.numer)) }
func secs(_ t: UInt64) -> Double { Double(t) * Double(tb.numer) / Double(tb.denom) / 1e9 }
if a[1] == "mon" {
    guard let s = src.first(where: { name($0).contains(a[2]) }), let t = Double(a[3]) else { fail("no source named \(a[2])") }
    var port = MIDIPortRef(); let t0 = mach_absolute_time()
    MIDIInputPortCreateWithBlock(client, "in" as CFString, &port) { list, _ in
        for p in list.unsafeSequence() { let n = Int(p.pointee.length), at = p.pointee.timeStamp
            let b = withUnsafeBytes(of: p.pointee.data) { Array($0.prefix(min(n, 256))) }
            print(String(format: "%9.3f ", at > t0 ? secs(at - t0) * 1000 : 0) + b.map { String(format: "%02X", $0) }.joined(separator: " ")) } }
    MIDIPortConnectSource(port, s, nil); RunLoop.main.run(until: Date().addingTimeInterval(t)); exit(0)
}
guard let d = dst.first(where: { name($0).contains(a[2]) }) else { fail("no destination named \(a[2])") }
var out = MIDIPortRef(); MIDIOutputPortCreate(client, "out" as CFString, &out)
func send(_ b: [UInt8], _ at: UInt64) { var l = MIDIPacketList(); let p = MIDIPacketListInit(&l); _ = MIDIPacketListAdd(&l, 1024, p, at, b.count, b); MIDISend(out, d, &l) }
send([0xFE], mach_absolute_time()); usleep(300000)                      // macOS sends the first message of a newly opened port up to 50 ms late: let it be one that does nothing
let t0 = mach_absolute_time() + ticks(0.05)
if a[1] == "send" {
    let gap = (Double(a[3]) ?? 0) / 1000; var i = 0
    for m in a.dropFirst(4) { var b: [UInt8] = [], s = Substring(m); while s.count >= 2 { b.append(UInt8(s.prefix(2), radix: 16) ?? 0); s = s.dropFirst(2) }; send(b, t0 + ticks(gap * Double(i))); i += 1 }
    usleep(UInt32((gap * Double(i) + 0.15) * 1e6))
} else if a[1] == "clock", a.count == 5, let bpm = Double(a[3]), let t = Double(a[4]) {
    let per = 60 / bpm / 24, n = Int(t / per); send([0xFA], t0)
    for k in 0..<n { send([0xF8], t0 + ticks(per * Double(k) + 0.001)); let ahead = secs(t0 + ticks(per * Double(k))) - secs(mach_absolute_time()); if ahead > 0.1 { usleep(UInt32((ahead - 0.1) * 1e6)) } }
    send([0xFC], t0 + ticks(per * Double(n) + 0.002)); usleep(300000)
} else { fail("unknown command") }
