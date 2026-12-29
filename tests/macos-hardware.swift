import Foundation

@main struct HardwareChecks {
    static func main() throws {
        let dir = URL(fileURLWithPath: CommandLine.arguments[1])
        let engine = Encoder(tools: URL(fileURLWithPath: CommandLine.arguments[2]))
        let input = dir.appendingPathComponent("源 片.mp4")
        let media = try engine.probe(input)
        var opt = Options()
        opt.tenBit = true
        opt.codec = .vtH264
        precondition(!opt.tenBit && opt.usesRate)
        opt.bitrate = 6000
        opt.subtitle = dir.appendingPathComponent("字幕.srt")
        opt.capFPS = true
        opt.height = 720
        for n in 0...2 {
            if n > 0 {
                opt.codec = .vtHEVC
                opt.tenBit = n == 2
                opt.container = n == 1 ? "mkv" : "mp4"
                opt.decode = n == 1 ? .cpu : .auto
                opt.audio = n == 1 ? .mute : .copy
                opt.subtitle = nil
            }
            let job = TaskSpec(input: input, options: opt)
            let args = opt.arguments(input: input, media: media, hardware: false, destination: job.output)
            precondition(args.contains(opt.codec.encoder) && args.contains("-b:v"))
            precondition(args[args.firstIndex(of: "-allow_sw")! + 1] == "0")
            precondition(!args.contains("-crf") && !args.contains("-preset") && !args.contains("-x265-params"))
            var started = false
            try engine.encode(job) { _, label in
                precondition(label.contains("硬编"))
                if !started { print(label); started = true }
            }
            let result = try engine.probe(job.output)
            precondition(started && result.codec == opt.codec.stream)
            precondition(result.height == 720 && result.width == 1280 && result.fps == 60)
            precondition(result.pixels == (opt.tenBit ? "yuv420p10le" : "yuv420p"))
            precondition(result.audio == (n == 1 ? "" : "aac"))
            print("PASS", job.output.lastPathComponent, result.summary)
        }
        opt.codec = .vtH264
        opt.tenBit = true
        do {
            try engine.encode(TaskSpec(input: dir.appendingPathComponent("h264.mp4"), options: opt)) { _,_ in }
            fatalError("accepted 10-bit H.264")
        } catch let error as Failure { precondition(error.localizedDescription.contains("8-bit")) }
        opt.tenBit = false
        opt.bitrate = 0
        do {
            try engine.encode(TaskSpec(input: dir.appendingPathComponent("h264.mp4"), options: opt)) { _,_ in }
            fatalError("accepted invalid bitrate")
        } catch let error as Failure { precondition(error.localizedDescription.contains("kbps")) }
        let files = try FileManager.default.contentsOfDirectory(atPath: dir.path)
        precondition(!files.contains { $0.hasPrefix(".giftia-") })
        print("PASS hardware option validation, no partial output")
    }
}
