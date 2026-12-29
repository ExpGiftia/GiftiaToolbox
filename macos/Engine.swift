import Foundation
import VideoToolbox

enum AppLanguage {
    static let codes = ["zh-Hans", "zh-Hant", "en", "ja"]
    static let names = ["简体中文", "繁體中文", "English", "日本語"]
    static let dictionaries: [String: [String: String]] = {
        var all = [String: [String: String]]()
        for code in codes {
            if let url = Bundle.main.url(forResource: code, withExtension: "json", subdirectory: "languages"),
               let data = try? Data(contentsOf: url) {
                all[code] = try? JSONDecoder().decode([String: String].self, from: data)
            }
        }
        return all
    }()
}
func loc(_ key: String, _ values: Any...) -> String {
    let language = UserDefaults.standard.string(forKey: "interfaceLanguage") ?? "zh-Hans"
    var text = AppLanguage.dictionaries[language]?[key] ?? key
    for (i, value) in values.enumerated() {
        text = text.replacingOccurrences(of: "%\(i+1)", with: String(describing: value))
    }
    return text
}

struct Failure: LocalizedError {
    let errorDescription: String?
    init(_ message: String) { errorDescription = message }
}

struct Media {
    let width, height: Int
    let codec, pixels, audio, transfer: String
    let duration, fps: Double

    var hardware: Bool {
        guard let type = ["h264": kCMVideoCodecType_H264, "hevc": kCMVideoCodecType_HEVC][codec],
              ["yuv420p", "yuvj420p", "yuv420p10le"].contains(pixels) else { return false }
        return VTIsHardwareDecodeSupported(type)
    }
    var hdr: Bool { ["smpte2084", "arib-std-b67"].contains(transfer) }
    var summary: String {
        let time = Int(duration)
        let rate = String(format: "%.2f", fps).replacingOccurrences(of: ".00", with: "")
        return [String(format: "%02d:%02d", time/60, time%60), "\(width) × \(height)",
                "\(rate) fps", codec.uppercased(), pixels.contains("10") ? "10-bit" : pixels,
                audio.isEmpty ? loc("无音轨") : audio.uppercased()].joined(separator: "  ·  ")
    }
}

enum Codec: String, CaseIterable {
    case x264, x265, vtH264 = "VT-H264", vtHEVC = "VT-HEVC"
    var accelerated: Bool { self == .vtH264 || self == .vtHEVC }
    var hevc: Bool { self == .x265 || self == .vtHEVC }
    var stream: String { hevc ? "hevc" : "h264" }
    var encoder: String { accelerated ? stream + "_videotoolbox" : "lib" + rawValue }
    var label: String {
        switch self {
        case .x264: return "x264 · H.264"
        case .x265: return "x265 · HEVC"
        case .vtH264: return loc("H.264 · 硬件加速")
        case .vtHEVC: return loc("HEVC · 硬件加速")
        }
    }
}
enum Audio: String, CaseIterable { case aac = "AAC · 128 kbps", copy = "复制音轨", mute = "移除音轨" }
enum Decode: String, CaseIterable { case auto = "自动 · VideoToolbox", cpu = "仅 CPU" }
enum Quality: String, CaseIterable { case crf = "恒定质量", rate = "目标码率" }

struct Options {
    var codec = Codec.x264 {
        didSet { if codec == .vtH264 { tenBit = false } }
    }
    var usesRate: Bool { codec.accelerated || quality == .rate }
    var quality = Quality.crf
    var crf = 17.9
    var bitrate = 6000
    var speed = "slower"
    var tenBit = false
    var decode = Decode.auto
    var audio = Audio.aac
    var container = "mp4"
    var height = 0
    var capFPS = false
    var subtitle: URL?
    var folder: URL?

    func output(_ input: URL) -> URL {
        let stem = input.deletingPathExtension().lastPathComponent
        return (folder ?? input.deletingLastPathComponent())
            .appendingPathComponent("\(stem)_\(codec.rawValue).\(container)")
    }

    func arguments(input: URL, media: Media, hardware: Bool, destination: URL) -> [String] {
        var args = ["-hide_banner", "-nostdin", "-n", "-xerror", "-loglevel", "warning", "-nostats", "-progress", "pipe:1"]
        if hardware { args += ["-hwaccel", "videotoolbox"] }
        args += ["-protocol_whitelist", "file,pipe", "-i", input.path, "-map", "0:V:0"]
        var filters: [String] = []
        if capFPS && media.fps > 60 { filters.append("fps=60") }
        if height > 0 { filters.append("scale=-2:'if(gt(ih,\(height)),\(height),ih)':flags=lanczos") }
        filters.append("pad=ceil(iw/2)*2:ceil(ih/2)*2")
        if let subtitle { filters.append("subtitles=caption." + subtitle.pathExtension.lowercased()) }
        args += ["-vf", filters.joined(separator: ","), "-c:v", codec.encoder, "-fps_mode", "passthrough"]
        if codec.accelerated {
            args += ["-allow_sw", "0", "-pix_fmt", tenBit ? "p010le" : "nv12",
                     "-profile:v", codec.hevc ? (tenBit ? "main10" : "main") : "high"]
        } else {
            args += ["-preset", speed, "-pix_fmt", tenBit ? "yuv420p10le" : "yuv420p"]
        }
        if usesRate { args += ["-b:v", "\(bitrate)k"] }
        else { args += ["-crf", String(format: "%.1f", crf)] }
        if codec.hevc && container == "mp4" { args += ["-tag:v", "hvc1"] }
        if codec == .x264 {
            // Preserve the original toolbox tuning when using its slower preset.
            if speed == "slower" {
                args += ["-x264-params", "ref=4:bframes=3:me=umh:min-keyint=1:scenecut=60:deblock=1,1:qcomp=0.5:psy-rd=0.3,0:aq-mode=2:aq-strength=0.8"]
            }
            if media.fps > 0 { args += ["-g", String(max(1, Int(min(capFPS ? 60 : 1000, media.fps).rounded()) * 10))] }
        } else if codec == .x265 {
            if speed == "slower" {
                args += ["-x265-params", "tu-intra-depth=3:tu-inter-depth=3:rdpenalty=2:me=3:subme=5:merange=44:b-intra=1:rect=0:amp=0:ref=5:weightb=1:bframes=8:aq-mode=1:aq-strength=1.0:rd=5:psy-rd=0.7:psy-rdoq=5.0:rdoq-level=1:sao=0:open-gop=0:rc-lookahead=80:scenecut=40:max-merge=4:qcomp=0.7:strong-intra-smoothing=0:deblock=-1,-1:qg-size=16"]
            }
        }
        switch audio {
        case .mute: args += ["-an"]
        case .copy: args += ["-map", "0:a:0?", "-c:a", "copy"]
        case .aac: args += ["-map", "0:a:0?", "-c:a", "aac", "-b:a", "128k"]
        }
        if container == "mp4" { args += ["-movflags", "+faststart"] }
        return args + [destination.path]
    }
}

struct TaskSpec {
    let input: URL
    let options: Options
    var output: URL { options.output(input) }
}

// One instance per job. The lock serializes launch, cancellation and exclusive publication.
final class Encoder: @unchecked Sendable {
    static let helpers = Bundle.main.bundleURL.appendingPathComponent("Contents/Helpers")
    let tools: URL
    private let lock = NSLock()
    private var running: Process?
    private var stopped = false
    init(tools: URL = Encoder.helpers) { self.tools = tools }

    func cancel() {
        lock.withLock {
            stopped = true
            if let p = running, p.isRunning { p.terminate() }
        }
    }

    private func run(_ name: String, _ args: [String], cwd: URL? = nil, output: URL? = nil,
                     progress: ((Double) -> Void)? = nil) throws -> Data {
        let p = Process(), pipe = Pipe()
        p.executableURL = tools.appendingPathComponent(name)
        p.arguments = args
        p.currentDirectoryURL = cwd
        p.standardOutput = pipe
        p.standardInput = FileHandle.nullDevice
        let log = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try Data().write(to: log, options: .withoutOverwriting)
        defer { try? FileManager.default.removeItem(at: log) }
        let errors = try FileHandle(forWritingTo: log)
        defer { try? errors.close() }
        p.standardError = errors
        var sink: FileHandle?
        if let output {
            try Data().write(to: output, options: .withoutOverwriting)
            sink = try FileHandle(forWritingTo: output)
            p.standardOutput = sink
        }
        defer { try? sink?.close() }
        try lock.withLock {
            if stopped { throw CancellationError() }
            try p.run()
            running = p
        }
        var buffer = Data()
        while sink == nil {
            let chunk = pipe.fileHandleForReading.availableData
            if chunk.isEmpty { break }
            buffer.append(chunk)
            if let progress {
                while let end = buffer.firstIndex(of: 10) {
                    let line = String(decoding: buffer[..<end], as: UTF8.self)
                    buffer.removeSubrange(...end)
                    if line.hasPrefix("out_time_us="), let us = Double(line.dropFirst(12)) {
                        progress(us / 1e6)
                    }
                }
            }
        }
        p.waitUntilExit()
        try lock.withLock {
            running = nil
            if stopped { throw CancellationError() }
        }
        guard p.terminationStatus == 0 else {
            let data = (try? Data(contentsOf: log, options: .mappedIfSafe)) ?? Data()
            throw Failure(loc("%1 退出码 %2\n", name, p.terminationStatus) + String(decoding: data.suffix(1800), as: UTF8.self))
        }
        return buffer
    }

    func probe(_ url: URL) throws -> Media {
        let data = try run("ffprobe", ["-v", "error", "-show_entries",
            "format=duration:stream=codec_type,codec_name,width,height,pix_fmt,color_transfer,avg_frame_rate:stream_disposition=attached_pic",
            "-of", "json", "-protocol_whitelist", "file,pipe", url.path])
        let dict = try JSONSerialization.jsonObject(with: data) as? [String:Any]
        let streams = dict?["streams"] as? [[String:Any]] ?? []
        guard let v = streams.first(where: {
            $0["codec_type"] as? String == "video" && ($0["disposition"] as? [String:Int])?["attached_pic"] != 1
        }), let w = v["width"] as? Int, let h = v["height"] as? Int, w > 0, h > 0 else {
            throw Failure(loc("没有可读取的视频轨道。"))
        }
        let fraction = (v["avg_frame_rate"] as? String ?? "").split(separator: "/").compactMap { Double($0) }
        let fps = fraction.count == 2 && fraction[1] > 0 ? fraction[0]/fraction[1] : 0
        let duration = Double((dict?["format"] as? [String:Any])?["duration"] as? String ?? "") ?? 0
        return Media(width: w, height: h, codec: v["codec_name"] as? String ?? "",
                     pixels: v["pix_fmt"] as? String ?? "",
                     audio: streams.first { $0["codec_type"] as? String == "audio" }?["codec_name"] as? String ?? "",
                     transfer: v["color_transfer"] as? String ?? "",
                     duration: duration.isFinite && duration < 1e10 && duration > 0 ? duration : 0,
                     fps: fps.isFinite ? fps : 0)
    }

    func encode(_ job: TaskSpec, report: @escaping (Double, String) -> Void) throws {
        let fm = FileManager.default, opt = job.options, output = job.output
        guard !fm.fileExists(atPath: output.path) else { throw Failure(loc("文件已存在，请更换目录或移走原文件。\n") + output.path) }
        if opt.codec == .vtH264 && opt.tenBit {
            throw Failure(loc("H.264 硬件编码仅支持 8-bit。请改用 HEVC 硬件编码或 x265。"))
        }
        if opt.usesRate && !(100...200000).contains(opt.bitrate) {
            throw Failure(loc("请输入 100 到 200000 kbps 之间的目标码率。"))
        }
        let stage = output.deletingLastPathComponent().appendingPathComponent(".giftia-" + UUID().uuidString)
        try fm.createDirectory(at: stage, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
        defer { try? fm.removeItem(at: stage) }
        let plugin = tools.appendingPathComponent("VmoePacked.dylib").path
        var source = job.input
        if source.pathExtension.lowercased() == "avs" {
            report(0, loc("读取 AVS 帧…"))
            source = stage.appendingPathComponent("frames.y4m")
            _ = try run("GiftiaAVS", [plugin, "y4m", job.input.path],
                        cwd: job.input.deletingLastPathComponent(), output: source)
        }
        let media = try probe(source)
        if media.hdr && !opt.tenBit { throw Failure(loc("检测到 HDR 信号，请选择 HEVC 硬件编码或 x265 并启用 10-bit。当前版本不执行 HDR 转 SDR。")) }
        if let sub = opt.subtitle {
            let ext = sub.pathExtension.lowercased()
            guard ["srt", "ass", "ssa"].contains(ext) else { throw Failure(loc("只支持 SRT、ASS、SSA 字幕。")) }
            let caption = stage.appendingPathComponent("caption." + ext)
            let original = sub.resolvingSymlinksInPath()
            let data = try Data(contentsOf: original, options: .mappedIfSafe)
            if ext != "srt" && data.range(of: Data(#"\~vmoe~pack("#.utf8)) != nil {
                do { _ = try run("GiftiaAVS", [plugin, "unpack", original.path], cwd: stage, output: caption) }
                catch is Failure { throw Failure(loc("读取压缩字幕失败，请检查文件是否完整。")) }
            } else { try data.write(to: caption) }
            if ext != "srt" {
                guard let text = try? String(contentsOf: caption, encoding: .utf8) else {
                    throw Failure(loc("请先将字幕另存为 UTF-8。"))
                }
                let special = #"(?i)\{[^}\r\n]*\\(?:~vmoe~|glass|bloom|rays|group|mask|[1-4$]?noise|3d|camera|light|hdr|blend)"#
                if text.range(of: special, options: .regularExpression) != nil || text.contains("&@") {
                    throw Failure(loc("扩展字幕需要 Windows 版 Vmoe 渲染器。请在 Windows 烧录特效后再导入成片。"))
                }
            }
        }
        let temp = stage.appendingPathComponent("output." + opt.container)
        let auto = opt.decode == .auto && media.hardware
        func attempt(_ hardware: Bool) throws {
            let decode = hardware ? loc("自动解码") : (auto ? loc("已切回 CPU 解码") : loc("CPU 解码"))
            let label = (opt.codec.accelerated ? loc("硬编") : loc("CPU 编码")) + " · " + decode
            report(0, label)
            let args = opt.arguments(input: source, media: media, hardware: hardware, destination: temp)
            _ = try run("ffmpeg", args, cwd: stage) { seconds in
                report(media.duration > 0 ? min(0.99, max(0, seconds/media.duration)) : 0, label)
            }
        }
        do {
            do { try attempt(auto) }
            catch is Failure where auto {
                try? fm.removeItem(at: temp)
                try attempt(false)
            }
        } catch let error as Failure where opt.codec.accelerated {
            throw Failure(loc("VideoToolbox 硬件编码任务失败。请检查素材和参数，或改用 x264 / x265。未自动切换软件编码。\n") + error.localizedDescription)
        }
        let result = try probe(temp)
        guard result.codec == opt.codec.stream,
              !opt.tenBit || result.pixels.contains("10"),
              opt.audio == .mute || media.audio.isEmpty || !result.audio.isEmpty
        else { throw Failure(loc("输出轨道或位深验证失败。")) }
        try lock.withLock {
            if stopped { throw CancellationError() }
            guard renamex_np(temp.path, output.path, UInt32(RENAME_EXCL)) == 0 else {
                throw Failure(loc("无法保存，目标文件可能已存在。\n") + String(cString: strerror(errno)))
            }
        }
    }
}
