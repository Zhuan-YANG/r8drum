// multirec: record chosen input channels of one CoreAudio device, while optionally playing a WAV out of chosen output channels.
// It talks to the device directly, at the sample rate it is already running at, and changes no setting: not the default device,
// not the rate, not a gain. (ears.swift uses the first two channels only; interfaces with many inputs need a choice.)
//   multirec list
//   multirec <device> <in channels, e.g. 1,2,3,4> <record.wav> <seconds> [<play.wav> <out channels, e.g. 1,2> <gain 0..1>]
// record.wav: 32-bit float, one channel per input in the order given. play.wav: 16-bit PCM, mono or stereo, at the device's rate.
import CoreAudio
import Foundation

func fail(_ s: String) -> Never { FileHandle.standardError.write((s + "\n").data(using: .utf8)!); exit(1) }
func addr(_ s: AudioObjectPropertySelector, _ sc: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> AudioObjectPropertyAddress {
    AudioObjectPropertyAddress(mSelector: s, mScope: sc, mElement: kAudioObjectPropertyElementMain)
}
func channels(_ dev: AudioObjectID, _ scope: AudioObjectPropertyScope) -> Int {
    var a = addr(kAudioDevicePropertyStreamConfiguration, scope), size: UInt32 = 0
    guard AudioObjectGetPropertyDataSize(dev, &a, 0, nil, &size) == noErr, size > 0 else { return 0 }
    let buf = UnsafeMutableRawPointer.allocate(byteCount: Int(size), alignment: 16); defer { buf.deallocate() }
    guard AudioObjectGetPropertyData(dev, &a, 0, nil, &size, buf) == noErr else { return 0 }
    return UnsafeMutableAudioBufferListPointer(buf.assumingMemoryBound(to: AudioBufferList.self)).reduce(0) { $0 + Int($1.mNumberChannels) }
}
struct Dev { let id: AudioObjectID, name: String, ins: Int, outs: Int, rate: Double }
func devices() -> [Dev] {
    var a = addr(kAudioHardwarePropertyDevices), size: UInt32 = 0
    AudioObjectGetPropertyDataSize(AudioObjectID(kAudioObjectSystemObject), &a, 0, nil, &size)
    var ids = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
    AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject), &a, 0, nil, &size, &ids)
    return ids.map { id in
        var n = addr(kAudioObjectPropertyName), name: Unmanaged<CFString>?, sz = UInt32(MemoryLayout<CFString?>.size)
        name = nil; AudioObjectGetPropertyData(id, &n, 0, nil, &sz, &name)
        var r = addr(kAudioDevicePropertyNominalSampleRate), rate = 0.0; sz = 8; AudioObjectGetPropertyData(id, &r, 0, nil, &sz, &rate)
        return Dev(id: id, name: (name?.takeRetainedValue() as String?) ?? "?", ins: channels(id, kAudioObjectPropertyScopeInput), outs: channels(id, kAudioObjectPropertyScopeOutput), rate: rate)
    }
}
let args = CommandLine.arguments
if args.count == 2 && args[1] == "list" { for d in devices() { print("\(d.name)\tin \(d.ins)\tout \(d.outs)\t\(Int(d.rate)) Hz") }; exit(0) }
guard args.count == 5 || args.count == 8, let seconds = Double(args[4]) else { fail("usage: multirec list | multirec <device> <in,in,...> <record.wav> <seconds> [<play.wav> <out,out> <gain>]") }
guard let dev = devices().first(where: { $0.name == args[1] }) else { fail("no device named \(args[1])") }
func list(_ s: String, _ max: Int, _ what: String) -> [Int] {
    let v = s.split(separator: ",").map { Int($0) ?? 0 }
    if v.isEmpty || v.contains(where: { $0 < 1 || $0 > max }) { fail("\(what) channels must be 1..\(max)") }
    return v.map { $0 - 1 }
}
let ins = list(args[2], dev.ins, "input"), total = Int(seconds * dev.rate)
var play: [Float] = [], playCh = 1, outs: [Int] = [], gain: Float = 0
if args.count == 8 {
    outs = list(args[6], dev.outs, "output"); gain = min(1, max(0, Float(args[7]) ?? 0))
    guard let w = FileManager.default.contents(atPath: args[5]).map({ [UInt8]($0) }), w.count > 44 else { fail("cannot read \(args[5])") }
    var p = 12
    while p + 8 <= w.count {
        let n = Int(w[p + 4]) | Int(w[p + 5]) << 8 | Int(w[p + 6]) << 16 | Int(w[p + 7]) << 24, id = String(bytes: w[p..<p + 4], encoding: .ascii) ?? ""
        if id == "fmt " { playCh = Int(w[p + 10]); let sr = Int(w[p + 12]) | Int(w[p + 13]) << 8 | Int(w[p + 14]) << 16
            if w[p + 22] != 16 || sr != Int(dev.rate) || playCh > 2 { fail("play.wav must be 16-bit, mono or stereo, \(Int(dev.rate)) Hz") } }
        if id == "data" { let e = min(w.count, p + 8 + n); var i = p + 8; while i + 1 < e { play.append(Float(Int16(bitPattern: UInt16(w[i]) | UInt16(w[i + 1]) << 8)) / 32768); i += 2 }; break }
        p += 8 + n + (n & 1)
    }
}
let rec = UnsafeMutablePointer<Float>.allocate(capacity: (total + 65536) * ins.count); rec.initialize(repeating: 0, count: (total + 65536) * ins.count)
var got = 0, pos = 0
var proc: AudioDeviceIOProcID?
/* a channel's place: channels are counted through the device's streams, each of them interleaved */
func sample(_ l: UnsafeMutableAudioBufferListPointer, _ c: Int) -> (UnsafeMutablePointer<Float>, Int)? {
    var k = c
    for b in l { let n = Int(b.mNumberChannels); if k < n { return b.mData.map { ($0.assumingMemoryBound(to: Float.self) + k, n) } }; k -= n }
    return nil
}
let st = AudioDeviceCreateIOProcIDWithBlock(&proc, dev.id, DispatchQueue(label: "io", qos: .userInteractive)) { _, inData, _, outData, _ in
    let il = UnsafeMutableAudioBufferListPointer(UnsafeMutablePointer(mutating: inData)), ol = UnsafeMutableAudioBufferListPointer(outData)
    for b in ol { if let d = b.mData { memset(d, 0, Int(b.mDataByteSize)) } }
    let n = il.first.map { Int($0.mDataByteSize) / 4 / max(1, Int($0.mNumberChannels)) } ?? 0
    if got < total { for (k, c) in ins.enumerated() { if let (p, s) = sample(il, c) { for i in 0..<n { rec[(got + i) * ins.count + k] = p[i * s] } } }; got += n }
    if !play.isEmpty { let m = ol.first.map { Int($0.mDataByteSize) / 4 / max(1, Int($0.mNumberChannels)) } ?? 0
        for (k, c) in outs.enumerated() { if let (p, s) = sample(ol, c) { for i in 0..<m { let j = (pos + i) * playCh + min(k, playCh - 1); p[i * s] = j < play.count ? play[j] * gain : 0 } } }; pos += m }
}
if st != noErr { fail("cannot open the device (\(st))") }
if AudioDeviceStart(dev.id, proc) != noErr { fail("cannot start the device") }
let end = Date().addingTimeInterval(seconds + 3)
while got < total && Date() < end { usleep(5000) }
AudioDeviceStop(dev.id, proc); AudioDeviceDestroyIOProcID(dev.id, proc!)
let frames = min(got, total); var h = Data()
func u32(_ v: Int) { var x = UInt32(v).littleEndian; h.append(Data(bytes: &x, count: 4)) }
func u16(_ v: Int) { var x = UInt16(v).littleEndian; h.append(Data(bytes: &x, count: 2)) }
let bytes = frames * ins.count * 4
h.append("RIFF".data(using: .ascii)!); u32(36 + bytes); h.append("WAVEfmt ".data(using: .ascii)!); u32(16); u16(3); u16(ins.count); u32(Int(dev.rate)); u32(Int(dev.rate) * ins.count * 4); u16(ins.count * 4); u16(32)
h.append("data".data(using: .ascii)!); u32(bytes); h.append(Data(bytes: rec, count: bytes))
FileManager.default.createFile(atPath: args[3], contents: h)
print("recorded \(frames) frames of channels \(args[2]) at \(Int(dev.rate)) Hz from \(dev.name)")
if frames == 0 { fail("nothing recorded: macOS may be waiting for microphone permission") }
