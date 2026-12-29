import Foundation

@main struct AVSTest {
    static func main() throws {
        let folder = URL(fileURLWithPath: CommandLine.arguments[1])
        let engine = Encoder(tools: URL(fileURLWithPath: CommandLine.arguments[2]))
        let input = folder.appendingPathComponent("测试.avs")
        var options = Options()
        options.speed = "fast"
        options.audio = .mute
        options.subtitle = folder.appendingPathComponent("effects.ass")
        let bad = TaskSpec(input: input, options: options)
        do {
            try engine.encode(bad) { _,_ in }
            fatalError("Unsupported ASS effect ignored")
        } catch let e as Failure { precondition(e.localizedDescription.contains("Vmoe")) }
        precondition(!FileManager.default.fileExists(atPath: bad.output.path))
        options.subtitle = folder.appendingPathComponent("zstd.ass")
        let job = TaskSpec(input: input, options: options)
        try engine.encode(job) { _,msg in print(msg) }
        let result = try engine.probe(job.output)
        precondition(result.codec == "h264" && result.width == 640 && result.fps == 30)
        precondition(result.audio.isEmpty)
        let files = try FileManager.default.contentsOfDirectory(atPath: folder.path)
        precondition(!files.contains { $0.hasPrefix(".giftia-") })
    }
}
