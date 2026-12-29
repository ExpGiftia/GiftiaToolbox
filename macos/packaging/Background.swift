import AppKit

// Finder overlays the app and Applications link at (150, 196) and (450, 196).
let bounds = CGRect(x: 0, y: 0, width: 600, height: 332)
for scale in [1, 2] {
    let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: 600 * scale,
        pixelsHigh: 332 * scale, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true,
        isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    bitmap.size = bounds.size
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bitmap)
    let navy = NSColor(srgbRed: 0.063, green: 0.082, blue: 0.243, alpha: 1)
    let blue = NSColor(srgbRed: 0.26, green: 0.39, blue: 0.81, alpha: 1)
    NSGradient(starting: .white, ending: NSColor(srgbRed: 0.87, green: 0.91, blue: 1, alpha: 1))!
        .draw(in: bounds, angle: -65)
    func title(_ string: String, y: CGFloat, size: CGFloat, weight: NSFont.Weight, color: NSColor) {
        let text = NSAttributedString(string: string, attributes: [
            .font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: color
        ])
        text.draw(at: CGPoint(x: (600 - text.size().width) / 2, y: y))
    }
    title("Giftia 工具箱", y: 252, size: 28, weight: .bold, color: navy)
    title("将左侧的应用拖到右侧的「应用程序」文件夹", y: 219, size: 15,
          weight: .medium, color: navy.withAlphaComponent(0.78))
    let arrow = NSBezierPath()
    arrow.move(to: CGPoint(x: 266, y: 136))
    arrow.line(to: CGPoint(x: 334, y: 136))
    arrow.move(to: CGPoint(x: 318, y: 152))
    arrow.line(to: CGPoint(x: 334, y: 136))
    arrow.line(to: CGPoint(x: 318, y: 120))
    arrow.lineJoinStyle = .round
    arrow.lineCapStyle = .round
    arrow.lineWidth = 5
    blue.setStroke()
    arrow.stroke()
    NSGraphicsContext.restoreGraphicsState()
    let file = scale == 1 ? "build/installer.png" : "build/installer@2x.png"
    try bitmap.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: file))
}
