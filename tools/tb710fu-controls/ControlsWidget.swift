import AppIntents
import Foundation
import SwiftUI
import WidgetKit

private enum TB710FUControlBridge {
    static let rotPath = "/Users/Shared/tb710fu_controls/autorotate"
    static let alsPath = "/Users/Shared/tb710fu_controls/autobrightness"
    static let alsReqPath = "/Users/Shared/tb710fu_controls/autobrightness.req"
    static let torchPath = "/Users/Shared/tb710fu_controls/torch"
    static let torchReqPath = "/Users/Shared/tb710fu_controls/torch.req"
    static let dtwPath = "/Users/Shared/tb710fu_controls/dtw"
    static let dtwReqPath = "/Users/Shared/tb710fu_controls/dtw.req"
    static let penPath = "/Users/Shared/tb710fu_controls/pen"
    static let penReqPath = "/Users/Shared/tb710fu_controls/pen.req"
    static let noSleepPath = "/Users/Shared/tb710fu_controls/nosleep"
    static let noSleepReqPath = "/Users/Shared/tb710fu_controls/nosleep.req"
    static let notifyName = "com.tb710fu.controls.changed" as CFString

    private static func readFlag(_ path: String, defaultValue: Bool) -> Bool {
        guard let s = try? String(contentsOfFile: path, encoding: .utf8) else { return defaultValue }
        return s.trimmingCharacters(in: .whitespacesAndNewlines) == "1"
    }

    private static func writeFlag(_ path: String, _ value: Bool) {
        let content = value ? "1\n" : "0\n"
        try? content.write(toFile: path, atomically: true, encoding: .utf8)
        CFNotificationCenterPostNotification(
            CFNotificationCenterGetDarwinNotifyCenter(),
            CFNotificationName(notifyName),
            nil, nil, true
        )
    }

    static func getAutoBrightness() -> Bool {
        readFlag(alsPath, defaultValue: true)
    }

    static func setAutoBrightness(_ value: Bool) {
        writeFlag(alsPath, value)
        writeFlag(alsReqPath, value)
    }

    static func getAutoRotate() -> Bool {
        readFlag(rotPath, defaultValue: false)
    }

    static func setAutoRotate(_ value: Bool) {
        writeFlag(rotPath, value)
    }

    static func getTorch() -> Bool {
        readFlag(torchPath, defaultValue: false)
    }

    static func setTorch(_ value: Bool) {
        writeFlag(torchPath, value)
        writeFlag(torchReqPath, value)
    }

    static func getDoubleTapWake() -> Bool {
        readFlag(dtwPath, defaultValue: true)
    }

    static func setDoubleTapWake(_ value: Bool) {
        writeFlag(dtwPath, value)
        writeFlag(dtwReqPath, value)
    }

    static func getPenEnabled() -> Bool {
        readFlag(penPath, defaultValue: true)
    }

    static func setPenEnabled(_ value: Bool) {
        writeFlag(penPath, value)
        writeFlag(penReqPath, value)
    }

    static func getBatteryKeepAwake() -> Bool {
        readFlag(noSleepPath, defaultValue: false)
    }

    static func setBatteryKeepAwake(_ value: Bool) {
        writeFlag(noSleepPath, value)
        writeFlag(noSleepReqPath, value)
    }
}

struct SetAutoBrightnessIntent: SetValueIntent {
    static var title: LocalizedStringResource = "自动亮度"
    @Parameter(title: "开启自动亮度")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setAutoBrightness(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.autobrightness")
        return .result()
    }
}

struct AutoBrightnessValueProvider: ControlValueProvider {
    var previewValue: Bool { true }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getAutoBrightness()
    }
}

struct AutoBrightnessControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.autobrightness",
            provider: AutoBrightnessValueProvider()
        ) { isOn in
            ControlWidgetToggle("自动亮度", isOn: isOn, action: SetAutoBrightnessIntent()) { active in
                Label(active ? "开启" : "关闭", systemImage: active ? "sun.max.fill" : "sun.min")
            }
        }
        .displayName("自动亮度")
        .description("开关 TB710FU 自动调节亮度")
    }
}

struct SetAutoRotateIntent: SetValueIntent {
    static var title: LocalizedStringResource = "自动旋转"
    @Parameter(title: "开启自动旋转")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setAutoRotate(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.autorotate")
        return .result()
    }
}

struct AutoRotateValueProvider: ControlValueProvider {
    var previewValue: Bool { false }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getAutoRotate()
    }
}

struct AutoRotateControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.autorotate",
            provider: AutoRotateValueProvider()
        ) { isOn in
            ControlWidgetToggle("自动旋转", isOn: isOn, action: SetAutoRotateIntent()) { active in
                Label(active ? "开启" : "已锁定", systemImage: active ? "rectangle.landscape.rotate" : "lock.rotation")
            }
        }
        .displayName("自动旋转")
        .description("根据重力传感器自动旋转屏幕")
    }
}

struct SetTorchIntent: SetValueIntent {
    static var title: LocalizedStringResource = "手电筒"
    @Parameter(title: "开启手电筒")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setTorch(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.torch")
        return .result()
    }
}

struct TorchValueProvider: ControlValueProvider {
    var previewValue: Bool { false }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getTorch()
    }
}

struct TorchControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.torch",
            provider: TorchValueProvider()
        ) { isOn in
            ControlWidgetToggle("手电筒", isOn: isOn, action: SetTorchIntent()) { active in
                Label(active ? "开启" : "关闭", systemImage: active ? "flashlight.on.fill" : "flashlight.off.fill")
            }
        }
        .displayName("手电筒")
        .description("开关 TB710FU 后置闪光灯手电筒")
    }
}

struct SetDoubleTapWakeIntent: SetValueIntent {
    static var title: LocalizedStringResource = "双击亮屏"
    @Parameter(title: "开启双击亮屏")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setDoubleTapWake(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.doubletapwake")
        return .result()
    }
}

struct DoubleTapWakeValueProvider: ControlValueProvider {
    var previewValue: Bool { true }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getDoubleTapWake()
    }
}

struct DoubleTapWakeControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.doubletapwake",
            provider: DoubleTapWakeValueProvider()
        ) { isOn in
            ControlWidgetToggle("双击亮屏", isOn: isOn, action: SetDoubleTapWakeIntent()) { active in
                Label(active ? "开启" : "关闭", systemImage: active ? "hand.tap.fill" : "hand.tap")
            }
        }
        .displayName("双击亮屏")
        .description("息屏状态下双击屏幕点亮")
    }
}

struct SetPenIntent: SetValueIntent {
    static var title: LocalizedStringResource = "手写笔"
    @Parameter(title: "开启手写笔")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setPenEnabled(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.pen")
        return .result()
    }
}

struct PenValueProvider: ControlValueProvider {
    var previewValue: Bool { true }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getPenEnabled()
    }
}

struct PenControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.pen",
            provider: PenValueProvider()
        ) { isOn in
            ControlWidgetToggle("手写笔", isOn: isOn, action: SetPenIntent()) { active in
                Label(active ? "开启" : "关闭", systemImage: active ? "pencil.tip.crop.circle.fill" : "pencil.slash")
            }
        }
        .displayName("手写笔")
        .description("开关 Lenovo Tab Pen Plus 主动式手写笔")
    }
}

struct SetBatteryKeepAwakeIntent: SetValueIntent {
    static var title: LocalizedStringResource = "电池防休眠"
    @Parameter(title: "开启电池防休眠")
    var value: Bool

    func perform() async throws -> some IntentResult {
        TB710FUControlBridge.setBatteryKeepAwake(value)
        ControlCenter.shared.reloadControls(ofKind: "com.tb710fu.controls.nosleep")
        return .result()
    }
}

struct BatteryKeepAwakeValueProvider: ControlValueProvider {
    var previewValue: Bool { false }
    func currentValue() async throws -> Bool {
        TB710FUControlBridge.getBatteryKeepAwake()
    }
}

struct BatteryKeepAwakeControl: ControlWidget {
    var body: some ControlWidgetConfiguration {
        StaticControlConfiguration(
            kind: "com.tb710fu.controls.nosleep",
            provider: BatteryKeepAwakeValueProvider()
        ) { isOn in
            ControlWidgetToggle("电池防休眠", isOn: isOn, action: SetBatteryKeepAwakeIntent()) { active in
                Label(active ? "开启" : "关闭", systemImage: active ? "cup.and.saucer.fill" : "moon.zzz")
            }
        }
        .displayName("电池防休眠")
        .description("电池模式下阻止系统自动休眠")
    }
}

@main
struct TB710FUControlsBundle: WidgetBundle {
    var body: some Widget {
        AutoBrightnessControl()
        AutoRotateControl()
        TorchControl()
        DoubleTapWakeControl()
        PenControl()
        BatteryKeepAwakeControl()
    }
}
