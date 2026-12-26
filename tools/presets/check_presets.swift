// Loads every preset into the built Audio Unit (the way a host does) and reads every control back.
// Run on macOS after the component is installed: swift tools/presets/check_presets.swift
import AudioToolbox
import Foundation

func fail(_ s: String) -> Never { print("PRESET CHECK FAILED: \(s)"); exit(1) }
func fourCC(_ s: String) -> OSType { s.utf8.reduce(0) { ($0 << 8) + OSType($1) } }

var desc = AudioComponentDescription(componentType: fourCC("aumi"), componentSubType: fourCC("Cnto"),
                                     componentManufacturer: fourCC("Pdot"), componentFlags: 0, componentFlagsMask: 0)
guard let comp = AudioComponentFindNext(nil, &desc) else { fail("Continuo is not installed") }

let list = try! JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: "tools/presets/expected.json")))
    as! [[String: Any]]
var checked = 0
for entry in list {
    let file = entry["file"] as! String
    let want = entry["normalised"] as! [String: Double]
    var made: AudioUnit?
    guard AudioComponentInstanceNew(comp, &made) == noErr, let au = made else { fail("cannot open the plugin") }
    guard AudioUnitInitialize(au) == noErr else { fail("cannot start the plugin") }

    let data = try! Data(contentsOf: URL(fileURLWithPath: "presets/" + file))
    var plist = try! PropertyListSerialization.propertyList(from: data, options: [], format: nil) as CFPropertyList
    let status = AudioUnitSetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0,
                                      &plist, UInt32(MemoryLayout<CFPropertyList>.size))
    if status != noErr { fail("\(file): the plugin refused it (error \(status))") }

    var size: UInt32 = 0
    AudioUnitGetPropertyInfo(au, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &size, nil)
    var ids = [AudioUnitParameterID](repeating: 0, count: Int(size) / MemoryLayout<AudioUnitParameterID>.size)
    AudioUnitGetProperty(au, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &ids, &size)

    var seen = Set<String>()
    for id in ids {
        var info = AudioUnitParameterInfo()
        var infoSize = UInt32(MemoryLayout<AudioUnitParameterInfo>.size)
        AudioUnitGetProperty(au, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &infoSize)
        var name = ""
        if info.flags.contains(.flag_HasCFNameString), let cf = info.cfNameString { name = cf.takeUnretainedValue() as String }
        guard let expected = want[name] else { continue }
        var value: AudioUnitParameterValue = 0
        AudioUnitGetParameter(au, id, kAudioUnitScope_Global, 0, &value)
        let got = Double((value - info.minValue) / (info.maxValue - info.minValue))
        if abs(got - expected) > 0.001 { fail("\(file): \(name) reads \(got), expected \(expected)") }
        seen.insert(name)
    }
    if seen.count != want.count { fail("\(file): only \(seen.count) of \(want.count) controls found") }
    AudioComponentInstanceDispose(au)
    checked += 1
}
print("PRESET CHECK OK: \(checked) presets loaded into the Audio Unit, \(list.count > 0 ? (list[0]["normalised"] as! [String: Double]).count : 0) controls each")
