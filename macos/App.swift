import SwiftUI

@MainActor final class AppDelegate: NSObject, NSApplicationDelegate {
    let queue = QueueModel()
    private let menus = MenuLanguage()
    private let startupLanguage = Bundle.main.preferredLocalizations.first
    func applicationDidFinishLaunching(_ notification: Notification) { menus.start() }
    func offerRestart(for code: String) {
        guard AppLanguage.codes.contains(code),
              let url = Bundle.main.url(forResource: code, withExtension: "lproj"),
              let bundle = Bundle(url: url) else { return }
        func message(_ key: String) -> String {
            bundle.localizedString(forKey: key, value: nil, table: nil)
        }
        // This preference belongs to Giftia only. AppKit reads it at launch.
        UserDefaults.standard.set([code], forKey: "AppleLanguages")
        UserDefaults.standard.synchronize()
        menus.refresh()
        guard code != startupLanguage else { return }
        let alert = NSAlert()
        alert.messageText = message("restartTitle")
        alert.informativeText = queue.busy ? message("running") : message("restartPrompt")
        if !queue.busy && !queue.items.isEmpty {
            alert.informativeText += "\n\n" + message("pending")
        }
        let now = alert.addButton(withTitle: message("restart"))
        now.isEnabled = !queue.busy
        let later = alert.addButton(withTitle: message("later"))
        later.keyEquivalent = "\u{1b}"
        if !queue.items.isEmpty { now.keyEquivalent = "" }
        guard alert.runModal() == .alertFirstButtonReturn, !queue.busy else { return }
        let config = NSWorkspace.OpenConfiguration()
        config.createsNewApplicationInstance = true
        config.activates = true
        NSWorkspace.shared.openApplication(at: Bundle.main.bundleURL, configuration: config) { app, _ in
            DispatchQueue.main.async {
                if let app, app.processIdentifier != ProcessInfo.processInfo.processIdentifier, !self.queue.busy {
                    NSApp.terminate(nil)
                } else {
                    let error = NSAlert()
                    error.messageText = message("restartError")
                    error.runModal()
                }
            }
        }
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { !queue.busy }
    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        guard queue.busy else { return .terminateNow }
        let alert = NSAlert()
        alert.messageText = loc("正在压制视频")
        alert.informativeText = loc("退出将停止剩余任务并清理未完成的输出。")
        alert.addButton(withTitle: loc("继续压制"))
        alert.addButton(withTitle: loc("停止并退出"))
        guard alert.runModal() == .alertSecondButtonReturn else { return .terminateCancel }
        queue.stop()
        Task {
            while queue.busy { try? await Task.sleep(for: .milliseconds(100)) }
            sender.reply(toApplicationShouldTerminate: true)
        }
        return .terminateLater
    }
}

@main struct Giftia: App {
    @AppStorage("interfaceLanguage") private var language = "zh-Hans"
    @NSApplicationDelegateAdaptor(AppDelegate.self) var delegate
    var body: some Scene {
        Window(loc("Giftia 工具箱"), id: "main") {
            Workspace(q: delegate.queue).id(language)
        }
        .defaultSize(width: 1000, height: 604)
        .windowResizability(.contentMinSize)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button(loc("添加视频…")) { delegate.queue.chooseFiles() }.keyboardShortcut("o")
                Button(loc("打开 AVS 脚本…")) { delegate.queue.chooseAVS() }.keyboardShortcut("o", modifiers: [.command, .shift])
            }
        }
        Settings {
            Form {
                Picker(loc("界面语言"), selection: Binding(get: { language }, set: { code in
                    guard code != language else { return }
                    language = code
                    DispatchQueue.main.async { delegate.offerRestart(for: code) }
                })) {
                    ForEach(AppLanguage.codes.indices, id: \.self) { i in
                        Label(AppLanguage.names[i], systemImage: "globe").tag(AppLanguage.codes[i])
                    }
                }
                Text(loc("自有代码采用 PolyForm Noncommercial 1.0.0，第三方组件保留各自许可。"))
                    .foregroundStyle(.secondary).font(.caption).fixedSize(horizontal: false, vertical: true)
            }.padding(24).frame(width: 460)
            .id(language)
        }
    }
}

struct Workspace: View {
    @ObservedObject var q: QueueModel
    @State private var dragging = false
    @Environment(\.colorScheme) var scheme
    private var panel: Color { scheme == .dark ? Color(white: 0.17) : .white }
    private var page: Color { scheme == .dark ? Color(white: 0.115) : Color(red: 0.956, green: 0.963, blue: 0.977) }
    private var accent: Color { scheme == .dark ? Color(red: 0.51, green: 0.66, blue: 1) : Color(red: 0.18, green: 0.35, blue: 0.83) }

    var body: some View {
        HStack(spacing: 0) {
            sidebar.frame(width: 252)
            Divider()
            VStack(spacing: 0) {
                header.padding(.horizontal, 24).padding(.vertical, 17)
                ScrollView {
                    VStack(spacing: 14) {
                        video
                        extras
                    }.padding(.horizontal, 24).padding(.bottom, 16)
                }
                .disabled(q.busy)
                Divider()
                footer
            }.background(page)
        }
        .frame(minWidth: 930, minHeight: 542)
        .tint(accent)
        .overlay {
            if dragging {
                RoundedRectangle(cornerRadius: 12).stroke(accent, style: StrokeStyle(lineWidth: 3, dash: [8]))
                    .background(accent.opacity(0.10)).allowsHitTesting(false)
            }
        }
        .dropDestination(for: URL.self) { files, _ in
            guard !q.busy else { return false }
            q.add(files)
            return true
        } isTargeted: { dragging = $0 && !q.busy }
        .alert(loc("Giftia 工具箱"), isPresented: Binding(get: { q.notice != nil }, set: { if !$0 { q.notice = nil } })) {
            Button(loc("好")) { q.notice = nil }
        } message: { Text(q.notice ?? "") }
    }

    var sidebar: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 10) {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 36, height: 36)
                Text("Giftia").font(.system(size: 23, weight: .bold, design: .rounded))
                Spacer()
                Button { q.chooseFiles() } label: { Image(systemName: "plus").fontWeight(.semibold) }
                    .help(loc("添加视频 ⌘O")).disabled(q.busy)
            }.padding(18)
            HStack {
                Text(loc("压制队列")).font(.headline)
                Spacer()
                Text("\(q.items.count)").monospacedDigit().foregroundStyle(.secondary)
            }.padding(.horizontal, 20).padding(.bottom, 9)
            if q.items.isEmpty {
                Button { q.chooseFiles() } label: {
                    VStack(spacing: 12) {
                        Image(systemName: "film.stack").font(.system(size: 32, weight: .light)).foregroundStyle(accent)
                        Text(loc("拖入视频或点击添加")).fontWeight(.medium)
                        Text(loc("支持多选  ·  ⌘O")).font(.caption).foregroundStyle(.secondary)
                    }
                    .frame(maxWidth: .infinity).frame(height: 154)
                    .background(accent.opacity(0.04), in: RoundedRectangle(cornerRadius: 12))
                    .overlay(RoundedRectangle(cornerRadius: 12).stroke(accent.opacity(0.45), style: StrokeStyle(lineWidth: 1.2, dash: [5])))
                    .contentShape(Rectangle())
                }.buttonStyle(.plain).padding(.horizontal, 16)
                Spacer()
            } else {
                List(q.items, selection: $q.selection) { item in
                    VStack(alignment: .leading, spacing: 6) {
                        HStack {
                            Image(systemName: item.error != nil ? "exclamationmark.triangle" : item.completed != nil ? "checkmark.circle" : "film")
                            Text(item.input.lastPathComponent).fontWeight(.medium).truncationMode(.middle).lineLimit(1)
                        }
                        Text("\(item.options.codec.rawValue)  ·  \(item.status)").font(.caption).foregroundStyle(.secondary)
                        if q.active == item.id {
                            ProgressView(value: item.progress).progressViewStyle(.linear)
                        }
                    }.padding(.vertical, 5).tag(item.id)
                }.listStyle(.sidebar).scrollContentBackground(.hidden)
                HStack {
                    Button(loc("移除所选")) { q.remove() }.disabled(q.current == nil)
                    Spacer()
                    Button(loc("清空队列")) { q.items.removeAll(); q.selection = nil }
                }.buttonStyle(.borderless).disabled(q.busy).padding(16)
            }
            Divider()
            HStack(spacing: 8) {
                Image(systemName: "cpu")
                Text(loc("%1 核 CPU  ·  串行压制", ProcessInfo.processInfo.activeProcessorCount)).font(.callout).lineLimit(1).minimumScaleFactor(0.75)
                Spacer()
                SettingsLink { Image(systemName: "gearshape") }.buttonStyle(.plain).help(loc("设置"))
                Button { showInfo() } label: { Image(systemName: "info.circle") }
                    .buttonStyle(.plain).help(loc("关于编码与硬件加速"))
            }.foregroundStyle(.secondary).padding(18)
        }.background(.regularMaterial)
    }

    func showInfo() {
        q.notice = [loc("自动解码失败时用 CPU 解码重试，编码器保持不变。"),
                    loc("字幕将烧入画面。HDR 不自动转 SDR，不保证保留动态元数据。"),
                    loc("自有代码采用 PolyForm Noncommercial 1.0.0，第三方组件保留各自许可。")].joined(separator: "\n\n")
    }

    var header: some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 6) {
                Text(q.current?.input.lastPathComponent ?? loc("压制设置"))
                    .font(.system(size: 22, weight: .semibold)).lineLimit(1).truncationMode(.middle)
                if let error = q.current?.error {
                    Button(loc("查看失败原因")) { q.notice = error }.buttonStyle(.link).foregroundStyle(.red)
                } else if let file = q.current?.completed {
                    Button(loc("在访达中显示成片")) { NSWorkspace.shared.activateFileViewerSelecting([file]) }.buttonStyle(.link)
                } else {
                    Text(q.current?.media?.summary ?? (q.current?.input.pathExtension.lowercased() == "avs" ? loc("AVS 脚本必须返回逐行 YV12 画面，暂不读取脚本音频。") : q.current == nil ? loc("先设置参数，或添加视频后逐个调整") : loc("正在读取视频信息…")))
                        .font(.callout).foregroundStyle(.secondary).lineLimit(1).minimumScaleFactor(0.85)
                }
            }
            Spacer()
            if q.items.count > 1 {
                Button(loc("应用到全部")) { q.applyAll() }.disabled(q.busy || q.current == nil)
                    .help(loc("复制到其他未完成任务，保留各自的字幕"))
            }
            Menu {
                Button { preset(0) } label: { Label(loc("小丸默认 · x264 CRF 17.9"), systemImage: "cpu") }
                Button { preset(1) } label: { Label(loc("1080p · 6000 kbps · 最高 60 fps"), systemImage: "rectangle.inset.filled") }
                Button { preset(2) } label: { Label(loc("原尺寸 · x264 CRF 18"), systemImage: "rectangle") }
                Button { preset(3) } label: { Label("HEVC · x265 10-bit", systemImage: "square.stack") }
                Divider()
                Button { preset(4) } label: { Label(loc("硬件加速 · H.264 1080p 6 Mbps"), systemImage: "bolt") }
                Button { preset(5) } label: { Label(loc("硬件加速 · HEVC 10-bit 20 Mbps"), systemImage: "bolt.fill") }
            } label: { Label(loc("套用预设"), systemImage: "slider.horizontal.3") }
            .fixedSize().disabled(q.busy)
        }
    }

    func preset(_ id: Int) {
        var opt = Options()
        opt.subtitle = q.options.subtitle
        opt.folder = q.options.folder
        if id == 1 { opt.quality = .rate; opt.height = 1080; opt.capFPS = true }
        if id == 2 { opt.crf = 18 }
        if id == 3 { opt.codec = .x265; opt.tenBit = true; opt.crf = 21 }
        if id == 4 { opt.codec = .vtH264; opt.height = 1080; opt.capFPS = true }
        if id == 5 { opt.codec = .vtHEVC; opt.tenBit = true; opt.bitrate = 20000 }
        q.options = opt
    }

    func card<Content: View>(_ name: String, _ icon: String, @ViewBuilder content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 13) {
            Label(name, systemImage: icon).font(.headline).foregroundStyle(accent)
            content()
        }.padding(17).frame(maxWidth: .infinity, alignment: .leading)
            .background(panel, in: RoundedRectangle(cornerRadius: 14))
            .overlay(RoundedRectangle(cornerRadius: 14).stroke(.primary.opacity(0.065)))
    }
    func field<Content: View>(_ name: String, _ symbol: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 8) {
            HStack(spacing: 5) {
                Image(systemName: symbol).font(.system(size: 12)).frame(width: 15).accessibilityHidden(true)
                Text(name).lineLimit(1).minimumScaleFactor(0.8)
            }.foregroundStyle(.secondary).frame(width: 102, alignment: .leading)
            content().labelsHidden()
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    var video: some View {
        card(loc("视频编码"), "video") {
            HStack(spacing: 26) {
                field(loc("编码器"), "cpu") {
                    Picker(loc("编码器"), selection: $q.options.codec) {
                        ForEach(Codec.allCases, id: \.self) { Label($0.label, systemImage: $0.accelerated ? "bolt" : "cpu").tag($0) }
                    }.pickerStyle(.menu)
                }
                field(loc("位深"), "square.stack") {
                    Picker(loc("位深"), selection: $q.options.tenBit) {
                        Text("8-bit").tag(false)
                        Text("10-bit").tag(true)
                    }.pickerStyle(.segmented).disabled(q.options.codec == .vtH264)
                }
            }
            if q.options.codec.accelerated {
                Label(q.options.codec == .vtH264 ? loc("VideoToolbox 硬件编码  ·  H.264 仅支持 8-bit") :
                      loc("VideoToolbox 硬件编码  ·  HEVC 支持 8-bit 和 10-bit"), systemImage: "bolt.fill")
                    .font(.callout).foregroundStyle(accent)
            } else {
                HStack(spacing: 26) {
                    field(loc("码率控制"), "slider.horizontal.3") {
                        Picker(loc("码率控制"), selection: $q.options.quality) {
                            ForEach(Quality.allCases, id: \.self) { Label(loc($0.rawValue), systemImage: $0 == .crf ? "slider.horizontal.3" : "chart.bar").tag($0) }
                        }
                    }
                    field(loc("速度"), "speedometer") {
                        Picker(loc("速度"), selection: $q.options.speed) {
                            ForEach(["ultrafast","superfast","veryfast","faster","fast","medium","slow","slower","veryslow"], id: \.self) { Label($0, systemImage: "speedometer").tag($0) }
                        }
                    }
                }
            }
            if !q.options.usesRate {
                field("CRF", "dial.low") {
                    Slider(value: $q.options.crf, in: 1...51, step: 0.1)
                    Text(String(format: "%.1f", q.options.crf)).monospacedDigit().fontWeight(.semibold).frame(width: 43)
                    Stepper(loc("调整 CRF"), value: $q.options.crf, in: 1...51, step: 0.1)
                    Text(loc("数值越小，画质越高")).font(.caption).foregroundStyle(.secondary)
                }
            } else {
                field(loc("目标码率"), "chart.bar") {
                    TextField("kbps", value: $q.options.bitrate, format: .number.grouping(.never)).frame(width: 92)
                    Stepper(loc("调整码率"), value: $q.options.bitrate, in: 100...200000, step: 100)
                    Text(loc("kbps  ·  单遍平均码率")).foregroundStyle(.secondary)
                }
            }
            Divider()
            HStack(spacing: 26) {
                field(loc("分辨率"), "rectangle") {
                    Picker(loc("分辨率"), selection: $q.options.height) {
                        Label(loc("保留原尺寸"), systemImage: "rectangle").tag(0)
                        ForEach([2160,1440,1080,720,480], id: \.self) { Label(loc("最高 %1p", $0), systemImage: "rectangle.compress.vertical").tag($0) }
                    }
                }
                field(loc("帧率"), "film") {
                    Picker(loc("帧率"), selection: $q.options.capFPS) {
                        Label(loc("保留原帧率"), systemImage: "film").tag(false)
                        Label(loc("最高 60 fps"), systemImage: "speedometer").tag(true)
                    }
                }
            }
            HStack(spacing: 26) {
                field(loc("解码"), "play.rectangle") {
                    Picker(loc("解码"), selection: $q.options.decode) {
                        ForEach(Decode.allCases, id: \.self) { Label(loc($0.rawValue), systemImage: $0 == .cpu ? "cpu" : "bolt").tag($0) }
                    }
                }
                field(loc("封装"), "shippingbox") {
                    Picker(loc("封装"), selection: $q.options.container) {
                        Text("MP4").tag("mp4")
                        Text("MKV").tag("mkv")
                    }.pickerStyle(.segmented)
                }
            }
        }
    }

    var extras: some View {
        card(loc("音频与字幕"), "waveform") {
            HStack(spacing: 26) {
                field(loc("音频"), "waveform") {
                    Picker(loc("音频"), selection: $q.options.audio) {
                        ForEach(Audio.allCases, id: \.self) { Label(loc($0.rawValue), systemImage: $0 == .mute ? "speaker.slash" : $0 == .copy ? "doc.on.doc" : "waveform").tag($0) }
                    }
                }
                field(loc("烧录字幕"), "captions.bubble") {
                    Button { q.chooseSub() } label: {
                        Label(q.options.subtitle?.lastPathComponent ?? loc("选择 ASS / SSA / SRT…"), systemImage: "captions.bubble").lineLimit(1).truncationMode(.middle)
                    }
                    if q.options.subtitle != nil {
                        Button { q.options.subtitle = nil } label: { Image(systemName: "xmark.circle.fill") }.buttonStyle(.plain)
                    }
                }
            }
        }
    }

    var footer: some View {
        HStack(spacing: 12) {
            Button { q.chooseFolder() } label: { Image(systemName: "folder").font(.title3) }
                .disabled(q.busy).help(loc("选择输出目录"))
            VStack(alignment: .leading, spacing: 4) {
                Text(q.current?.spec.output.lastPathComponent ?? loc("文件名_%1.%2", q.options.codec.rawValue, q.options.container))
                    .fontWeight(.medium).lineLimit(1).truncationMode(.middle)
                Text(q.options.folder?.path ?? loc("与源文件相同的目录")).foregroundStyle(.secondary)
                    .font(.caption).lineLimit(1).truncationMode(.middle)
            }
            if q.options.folder != nil {
                Button { q.options.folder = nil } label: { Image(systemName: "arrow.uturn.backward") }
                    .buttonStyle(.borderless).disabled(q.busy).help(loc("恢复到源文件目录"))
            }
            Spacer()
            if q.busy {
                if let item = q.items.first(where: { $0.id == q.active }) {
                    Text("\(Int(item.progress*100))%").monospacedDigit()
                }
                Button(q.stopping ? loc("正在停止…") : loc("停止队列")) { q.stop() }
                    .controlSize(.large).disabled(q.stopping)
            } else {
                Button { q.start() } label: {
                    Label(q.ready.count > 1 ? loc("开始压制 (%1)", q.ready.count) : loc("开始压制"), systemImage: "play.fill")
                        .frame(minWidth: 100)
                }
                .buttonStyle(.borderedProminent).controlSize(.large)
                .disabled(q.ready.isEmpty || q.items.contains { $0.media == nil && $0.error == nil })
            }
        }.padding(.horizontal, 24).padding(.vertical, 16).background(panel)
    }
}
