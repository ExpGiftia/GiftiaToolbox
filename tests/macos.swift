import Foundation

@main struct Check {
    static func main() throws {
        let dir = URL(fileURLWithPath: CommandLine.arguments[1])
        let tools = URL(fileURLWithPath: CommandLine.arguments[2])
        let encoder = Encoder(tools: tools)
        let source = dir.appendingPathComponent("源 片'段.mp4")
        var opt = Options()
        opt.subtitle = dir.appendingPathComponent("字 幕'[,].srt")
        let a = TaskSpec(input: source, options: opt)
        try encoder.encode(a) { print("x264", $1, $0) }
        let original = try Data(contentsOf: a.output)
        do {
            try encoder.encode(a) { _,_ in }
            fatalError("overwrote existing file")
        } catch is Failure {}
        let after = try Data(contentsOf: a.output)
        precondition(original == after)
        opt.codec = .x265
        opt.container = "mkv"
        opt.tenBit = true
        opt.height = 144
        opt.decode = .cpu
        opt.audio = .copy
        opt.subtitle = nil
        let b = TaskSpec(input: a.output, options: opt)
        try encoder.encode(b) { print("x265", $1, $0) }
        let m = try encoder.probe(b.output)
        precondition(m.height == 144 && m.audio == "aac" && m.pixels == "yuv420p10le")
        opt.container = "mp4"
        opt.audio = .mute
        opt.quality = .rate
        opt.bitrate = 800
        opt.capFPS = true
        opt.speed = "fast"
        opt.decode = .auto
        let c = TaskSpec(input: b.output, options: opt)
        try encoder.encode(c) { print("HEVC", $1, $0) }
        let out = try encoder.probe(c.output)
        precondition(out.audio.isEmpty && out.fps == 24)
        let cancel = Encoder(tools: tools)
        let pending = TaskSpec(input: c.output, options: opt)
        do {
            try cancel.encode(pending) { _,_ in cancel.cancel() }
            fatalError("cancel ignored")
        } catch is CancellationError {}
        precondition(!FileManager.default.fileExists(atPath: pending.output.path))
        opt.codec = .x264
        opt.height = 1080
        let high = TaskSpec(input: dir.appendingPathComponent("120.mp4"), options: opt)
        try encoder.encode(high) { _,_ in }
        let capped = try encoder.probe(high.output)
        precondition(capped.fps == 60 && capped.height == 180 && capped.pixels.contains("10"))
        let files = try FileManager.default.contentsOfDirectory(atPath: dir.path)
        precondition(!files.contains { $0.hasPrefix(".giftia-") })
        print("OK · codec, depth, audio, resolution, frame rate, collision, cancellation")
    }
}
