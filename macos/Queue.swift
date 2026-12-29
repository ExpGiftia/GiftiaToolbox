import SwiftUI
import UniformTypeIdentifiers

struct Item: Identifiable {
    let id = UUID()
    let input: URL
    var options: Options
    var media: Media?
    var status = loc("读取中")
    var progress = 0.0
    var error: String?
    var completed: URL?
    var spec: TaskSpec { TaskSpec(input: input, options: options) }
}

@MainActor final class QueueModel: ObservableObject {
    @Published var items: [Item] = []
    @Published var selection: UUID?
    @Published var template = Options()
    @Published var busy = false
    @Published var stopping = false
    @Published var notice: String?
    @Published var active: UUID?
    private var worker: Encoder?
    private var pending = [UUID]()
    private let probeQueue = DispatchQueue(label: "Giftia.probe", qos: .userInitiated)
    private let extensions = Set(["mov","mp4","m4v","mkv","avi","mts","m2ts","ts","webm","flv","wmv","mpg","mpeg","mxf","vob","3gp","ogv"])

    var index: Int? { items.firstIndex { $0.id == selection } }
    var current: Item? { index.map { items[$0] } }
    var options: Options {
        get { current?.options ?? template }
        set {
            guard !busy else { return }
            if let index {
                items[index].options = newValue
                reset(index)
            } else { template = newValue }
        }
    }
    var ready: [Item] { items.filter { ($0.media != nil || $0.input.pathExtension.lowercased() == "avs") && $0.completed == nil } }
    func reset(_ i: Int) {
        guard items[i].media != nil || items[i].input.pathExtension.lowercased() == "avs" else { return }
        items[i].status = loc("待压制")
        items[i].completed = nil
        items[i].progress = 0
        items[i].error = nil
    }
    func applyAll() {
        let value = options
        for i in items.indices where items[i].id != selection && items[i].completed == nil {
            let own = items[i].options.subtitle
            items[i].options = value
            items[i].options.subtitle = own
            reset(i)
        }
    }
    func remove() {
        guard let index, !busy else { return }
        items.remove(at: index)
        selection = items.isEmpty ? nil : items[min(index, items.count-1)].id
    }
    func chooseFiles() {
        let panel = NSOpenPanel()
        panel.allowsMultipleSelection = true
        panel.allowedContentTypes = [.movie] + extensions.compactMap { UTType(filenameExtension: $0) }
        if panel.runModal() == .OK { add(panel.urls) }
    }
    func chooseAVS() {
        guard !busy else { return }
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [UTType(filenameExtension: "avs") ?? .data]
        guard panel.runModal() == .OK, let input = panel.url, input.pathExtension.lowercased() == "avs" else { return }
        let alert = NSAlert()
        alert.messageText = loc("此应用仅会在你明确选择 AVS 文件后运行脚本。请仅选择可信脚本。")
        alert.informativeText = loc("AVS 脚本必须返回逐行 YV12 画面，暂不读取脚本音频。")
        alert.addButton(withTitle: loc("取消"))
        alert.addButton(withTitle: loc("运行脚本"))
        guard alert.runModal() == .alertSecondButtonReturn else { return }
        if let old = items.first(where: { $0.input == input }) { selection = old.id; return }
        var value = options
        value.audio = .mute
        value.subtitle = nil
        var item = Item(input: input, options: value)
        item.status = loc("待压制")
        items.append(item)
        selection = item.id
    }
    func chooseFolder() {
        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.canCreateDirectories = true
        if panel.runModal() == .OK { options.folder = panel.url }
    }
    func chooseSub() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = ["ass","srt","ssa"].compactMap { UTType(filenameExtension: $0) }
        if panel.runModal() == .OK { options.subtitle = panel.url }
    }
    func add(_ urls: [URL]) {
        guard !busy else { return }
        var added = false
        for input in urls where input.isFileURL && extensions.contains(input.pathExtension.lowercased()) {
            if let found = items.first(where: { $0.input == input }) {
                selection = found.id
                added = true
                continue
            }
            var value = options
            if !items.isEmpty { value.subtitle = nil }
            let item = Item(input: input, options: value)
            items.append(item)
            if !added { selection = item.id }
            added = true
            let id = item.id
            probeQueue.async {
                let result = Result { try Encoder().probe(input) }
                DispatchQueue.main.async {
                    guard let i = self.items.firstIndex(where: { $0.id == id }) else { return }
                    switch result {
                    case .success(let media):
                        self.items[i].media = media
                        self.items[i].status = loc("待压制")
                        if media.hdr && self.items[i].options.codec != .vtH264 { self.items[i].options.tenBit = true }
                    case .failure(let error):
                        self.items[i].status = loc("读取失败")
                        self.items[i].error = error.localizedDescription
                    }
                }
            }
        }
        if !added { notice = loc("请选择 MP4、MOV、MKV 等视频文件。") }
    }

    func start() {
        guard !busy, !ready.isEmpty else { return }
        var paths = Set<String>()
        for item in ready {
            let output = item.spec.output
            if !paths.insert(output.resolvingSymlinksInPath().standardizedFileURL.path).inserted ||
                FileManager.default.fileExists(atPath: output.path) {
                selection = item.id
                notice = loc("目标已存在或与其他任务重名，请调整输出目录。\n") + output.path
                return
            }
        }
        pending = ready.map(\.id)
        busy = true
        next()
    }
    func stop() {
        guard busy else { return }
        stopping = true
        pending.removeAll()
        worker?.cancel()
    }
    private func next() {
        guard !pending.isEmpty else {
            busy = false
            stopping = false
            worker = nil
            active = nil
            return
        }
        let id = pending.removeFirst()
        guard let i = items.firstIndex(where: { $0.id == id }) else { next(); return }
        active = id
        selection = id
        reset(i)
        let job = items[i].spec, engine = Encoder()
        worker = engine
        DispatchQueue.global(qos: .userInitiated).async {
            let result = Result {
                try engine.encode(job) { value, label in
                    DispatchQueue.main.async {
                        guard self.active == id else { return }
                        self.items[i].status = label
                        self.items[i].progress = value
                    }
                }
            }
            DispatchQueue.main.async {
                switch result {
                case .success:
                    self.items[i].progress = 1
                    self.items[i].completed = job.output
                    self.items[i].status = loc("已完成")
                case .failure(let error):
                    if error is CancellationError {
                        self.items[i].status = loc("已取消")
                    } else {
                        self.items[i].status = loc("压制失败")
                        self.items[i].error = error.localizedDescription
                    }
                }
                self.next()
            }
        }
    }
}
