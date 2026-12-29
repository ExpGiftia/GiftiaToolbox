import SwiftUI

@MainActor final class AppDelegate: NSObject, NSApplicationDelegate {
    let queue = QueueModel()
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { !queue.busy }
    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        guard queue.busy else { return .terminateNow }
        let alert = NSAlert()
        alert.messageText = "正在压制视频"
        alert.informativeText = "退出将停止剩余任务并清理未完成的输出。"
        alert.addButton(withTitle: "继续压制")
        alert.addButton(withTitle: "停止并退出")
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
    @NSApplicationDelegateAdaptor(AppDelegate.self) var delegate
    var body: some Scene {
        Window("Giftia 工具箱", id: "main") {
            Workspace(q: delegate.queue)
        }
        .defaultSize(width: 1000, height: 604)
        .windowResizability(.contentMinSize)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("添加视频…") { delegate.queue.chooseFiles() }.keyboardShortcut("o")
            }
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
        .alert("Giftia 工具箱", isPresented: Binding(get: { q.notice != nil }, set: { if !$0 { q.notice = nil } })) {
            Button("好") { q.notice = nil }
        } message: { Text(q.notice ?? "") }
    }

    var sidebar: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 10) {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 36, height: 36)
                Text("Giftia").font(.system(size: 23, weight: .bold, design: .rounded))
                Spacer()
                Button { q.chooseFiles() } label: { Image(systemName: "plus").fontWeight(.semibold) }
                    .help("添加视频 ⌘O").disabled(q.busy)
            }.padding(18)
            HStack {
                Text("压制队列").font(.headline)
                Spacer()
                Text("\(q.items.count)").monospacedDigit().foregroundStyle(.secondary)
            }.padding(.horizontal, 20).padding(.bottom, 9)
            if q.items.isEmpty {
                Button { q.chooseFiles() } label: {
                    VStack(spacing: 12) {
                        Image(systemName: "film.stack").font(.system(size: 32, weight: .light)).foregroundStyle(accent)
                        Text("拖入视频或点击添加").fontWeight(.medium)
                        Text("支持多选  ·  ⌘O").font(.caption).foregroundStyle(.secondary)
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
                    Button("移除所选") { q.remove() }.disabled(q.current == nil)
                    Spacer()
                    Button("清空队列") { q.items.removeAll(); q.selection = nil }
                }.buttonStyle(.borderless).disabled(q.busy).padding(16)
            }
            Divider()
            HStack(spacing: 8) {
                Image(systemName: "cpu")
                Text("\(ProcessInfo.processInfo.activeProcessorCount) 核 CPU  ·  串行压制").font(.callout)
                Spacer()
                Button { showInfo() } label: { Image(systemName: "info.circle") }
                    .buttonStyle(.plain).help("关于编码与硬件加速")
            }.foregroundStyle(.secondary).padding(18)
        }.background(.regularMaterial)
    }

    func showInfo() {
        q.notice = """
        x264 与 x265 使用 CPU 编码。自动模式会在兼容的 H.264、HEVC 素材上请求 VideoToolbox 解码，失败后以 CPU 重试。

        输出采用 4:2:0，音频取第一条音轨。字幕会烧入画面。HDR 不自动转 SDR，未验证动态元数据保留。

        FFmpeg 可执行文件及随附的许可说明见应用包 Contents/Helpers 与 Contents/Resources。
        """
    }

    var header: some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 6) {
                Text(q.current?.input.lastPathComponent ?? "压制设置")
                    .font(.system(size: 22, weight: .semibold)).lineLimit(1).truncationMode(.middle)
                if let error = q.current?.error {
                    Button("查看失败原因") { q.notice = error }.buttonStyle(.link).foregroundStyle(.red)
                } else if let file = q.current?.completed {
                    Button("在访达中显示成片") { NSWorkspace.shared.activateFileViewerSelecting([file]) }.buttonStyle(.link)
                } else {
                    Text(q.current?.media?.summary ?? (q.current == nil ? "先设置参数，或添加视频后逐个调整" : "正在读取视频信息…"))
                        .font(.callout).foregroundStyle(.secondary).lineLimit(1).minimumScaleFactor(0.85)
                }
            }
            Spacer()
            if q.items.count > 1 {
                Button("应用到全部") { q.applyAll() }.disabled(q.busy || q.current == nil)
                    .help("复制到其他未完成任务，保留各自的字幕")
            }
            Menu {
                Button("小丸默认 · x264 CRF 17.9") { preset(0) }
                Button("1080p · 6000 kbps · 最高 60 fps") { preset(1) }
                Button("原尺寸 · x264 CRF 18") { preset(2) }
                Button("HEVC · x265 10-bit") { preset(3) }
            } label: { Label("套用预设", systemImage: "slider.horizontal.3") }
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
    func field<Content: View>(_ name: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 8) {
            Text(name).foregroundStyle(.secondary).frame(width: 56, alignment: .leading)
            content().labelsHidden()
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    var video: some View {
        card("视频编码", "video") {
            HStack(spacing: 26) {
                field("编码器") {
                    Picker("编码器", selection: $q.options.codec) {
                        Text("x264 · H.264").tag(Codec.x264)
                        Text("x265 · HEVC").tag(Codec.x265)
                    }.pickerStyle(.segmented)
                }
                field("位深") {
                    Picker("位深", selection: $q.options.tenBit) {
                        Text("8-bit").tag(false)
                        Text("10-bit").tag(true)
                    }.pickerStyle(.segmented)
                }
            }
            HStack(spacing: 26) {
                field("码率控制") {
                    Picker("码率控制", selection: $q.options.quality) {
                        ForEach(Quality.allCases, id: \.self) { Text($0.rawValue).tag($0) }
                    }
                }
                field("速度") {
                    Picker("速度", selection: $q.options.speed) {
                        ForEach(["ultrafast","superfast","veryfast","faster","fast","medium","slow","slower","veryslow"], id: \.self) { Text($0).tag($0) }
                    }
                }
            }
            if q.options.quality == .crf {
                field("CRF") {
                    Slider(value: $q.options.crf, in: 1...51, step: 0.1)
                    Text(String(format: "%.1f", q.options.crf)).monospacedDigit().fontWeight(.semibold).frame(width: 43)
                    Stepper("调整 CRF", value: $q.options.crf, in: 1...51, step: 0.1)
                    Text("数值越小，画质越高").font(.caption).foregroundStyle(.secondary)
                }
            } else {
                field("目标码率") {
                    TextField("kbps", value: $q.options.bitrate, format: .number.grouping(.never)).frame(width: 92)
                    Stepper("调整码率", value: $q.options.bitrate, in: 100...200000, step: 100)
                    Text("kbps  ·  单遍平均码率").foregroundStyle(.secondary)
                }
            }
            Divider()
            HStack(spacing: 26) {
                field("分辨率") {
                    Picker("分辨率", selection: $q.options.height) {
                        Text("保留原尺寸").tag(0)
                        ForEach([2160,1440,1080,720,480], id: \.self) { Text("最高 \($0)p").tag($0) }
                    }
                }
                field("帧率") {
                    Picker("帧率", selection: $q.options.capFPS) {
                        Text("保留原帧率").tag(false)
                        Text("最高 60 fps").tag(true)
                    }
                }
            }
            HStack(spacing: 26) {
                field("解码") {
                    Picker("解码", selection: $q.options.decode) {
                        ForEach(Decode.allCases, id: \.self) { Text($0.rawValue).tag($0) }
                    }
                }
                field("封装") {
                    Picker("封装", selection: $q.options.container) {
                        Text("MP4").tag("mp4")
                        Text("MKV").tag("mkv")
                    }.pickerStyle(.segmented)
                }
            }
        }
    }

    var extras: some View {
        card("音频与字幕", "waveform") {
            HStack(spacing: 26) {
                field("音频") {
                    Picker("音频", selection: $q.options.audio) {
                        ForEach(Audio.allCases, id: \.self) { Text($0.rawValue).tag($0) }
                    }
                }
                field("烧录字幕") {
                    Button { q.chooseSub() } label: {
                        Text(q.options.subtitle?.lastPathComponent ?? "选择 ASS / SSA / SRT…").lineLimit(1).truncationMode(.middle)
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
                .disabled(q.busy).help("选择输出目录")
            VStack(alignment: .leading, spacing: 4) {
                Text(q.current?.spec.output.lastPathComponent ?? "文件名_\(q.options.codec.rawValue).\(q.options.container)")
                    .fontWeight(.medium).lineLimit(1).truncationMode(.middle)
                Text(q.options.folder?.path ?? "与源文件相同的目录").foregroundStyle(.secondary)
                    .font(.caption).lineLimit(1).truncationMode(.middle)
            }
            if q.options.folder != nil {
                Button { q.options.folder = nil } label: { Image(systemName: "arrow.uturn.backward") }
                    .buttonStyle(.borderless).disabled(q.busy).help("恢复到源文件目录")
            }
            Spacer()
            if q.busy {
                if let item = q.items.first(where: { $0.id == q.active }) {
                    Text("\(Int(item.progress*100))%").monospacedDigit()
                }
                Button(q.stopping ? "正在停止…" : "停止队列") { q.stop() }
                    .controlSize(.large).disabled(q.stopping)
            } else {
                Button { q.start() } label: {
                    Label(q.ready.count > 1 ? "开始压制 (\(q.ready.count))" : "开始压制", systemImage: "play.fill")
                        .frame(minWidth: 100)
                }
                .buttonStyle(.borderedProminent).controlSize(.large)
                .disabled(q.ready.isEmpty || q.items.contains { $0.media == nil && $0.error == nil })
            }
        }.padding(.horizontal, 24).padding(.vertical, 16).background(panel)
    }
}
