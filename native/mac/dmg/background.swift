// background.swift OUT.png SCALE : the picture behind the icons in the window of the disk image: the landscape of the guide (drawslop-docs.pages.dev), with the steps to open an app macOS does not know.
// Finder puts the icons on it, where look.py says: both in the sky, where their black names can be read.
import AppKit

let size = NSSize(width: 660, height: 624)
let out = CommandLine.arguments[1], scale = Double(CommandLine.arguments[2])!

func color(_ hex: Int) -> NSColor {
    NSColor(deviceRed: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255, alpha: 1)
}
let sky = color(0xFBE0B5), cloud = color(0xFFF8EA), sun = color(0xF4744F), ink = color(0x1B1B22)
let mountain = color(0x8D7AB0), mountainGrain = color(0xA797D6), snow = color(0xFFF3E2)
let farHill = color(0x419F87), nearHill = color(0x1E6B5E), grass = color(0x35A077), blade = color(0x93CC78)
let leaves = color(0x16564B), leavesLight = color(0x2F8068), trunk = color(0x6B3F2C)
let wall = color(0xFFF1DE), roof = color(0xC9412E), chimney = color(0x8C3226), window = color(0xF8B042), blue = color(0x2B4F8F)
let cream = color(0xFFF3DF), paleGreen = color(0xCDE6D3)

// The same dots every time, so the picture only changes when this file does.
struct Dice: RandomNumberGenerator {
    var state: UInt64 = 7
    mutating func next() -> UInt64 {
        state = state &* 6364136223846793005 &+ 1442695040888963407
        return state ^ (state >> 31)
    }
}
var dice = Dice()
func random(_ range: ClosedRange<Double>) -> Double { Double.random(in: range, using: &dice) }

// y counts from the top here, as it does in Finder.
let bitmap = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size.width * scale), pixelsHigh: Int(size.height * scale), bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
let canvas = NSGraphicsContext(bitmapImageRep: bitmap)!.cgContext
canvas.scaleBy(x: scale, y: -scale)
canvas.translateBy(x: 0, y: -size.height)
NSGraphicsContext.current = NSGraphicsContext(cgContext: canvas, flipped: true)

func point(_ x: Double, _ y: Double) -> NSPoint { NSPoint(x: x, y: y) }

func polygon(_ points: [NSPoint]) -> NSBezierPath {
    let path = NSBezierPath()
    path.move(to: points[0])
    points.dropFirst().forEach { path.line(to: $0) }
    path.close()
    return path
}

func fill(_ path: NSBezierPath, _ color: NSColor) {
    color.setFill()
    path.fill()
}

func box(_ x: Double, _ y: Double, _ width: Double, _ height: Double) -> NSRect { NSRect(x: x, y: y, width: width, height: height) }
func disc(_ x: Double, _ y: Double, _ radius: Double) -> NSBezierPath { NSBezierPath(ovalIn: box(x - radius, y - radius, radius * 2, radius * 2)) }

func grain(in path: NSBezierPath, _ color: NSColor, count: Int) {
    NSGraphicsContext.saveGraphicsState()
    path.addClip()
    let area = path.bounds
    for _ in 0..<count { fill(disc(random(area.minX...area.maxX), random(area.minY...area.maxY), random(0.3...0.9)), color) }
    NSGraphicsContext.restoreGraphicsState()
}

/// A stroke of chalk along `at`, which gives a place for 0...1: thin where it starts, with paper showing through.
func chalk(_ color: NSColor, width: Double, thinStart: Bool, at: (Double) -> NSPoint) {
    for _ in 0..<5200 {
        let along = random(0...1), middle = at(along)
        let half = width / 2 * (thinStart ? 0.35 + 0.65 * min(1, along * 2.5) : 1)
        let angle = random(0...(2 * .pi)), away = half * random(0...1).squareRoot()
        fill(disc(middle.x + cos(angle) * away, middle.y + sin(angle) * away, random(0.3...0.8)), color)
    }
}

/// A brush stroke that is thick in the middle and bends up.
func dash(x: Double, y: Double, length: Double, color: NSColor) {
    let path = NSBezierPath()
    path.move(to: point(x, y))
    path.curve(to: point(x + length, y), controlPoint1: point(x + length * 0.3, y - 9), controlPoint2: point(x + length * 0.7, y - 9))
    path.curve(to: point(x, y), controlPoint1: point(x + length * 0.7, y - 4), controlPoint2: point(x + length * 0.3, y - 4))
    fill(path, color)
}

func drawCloud(x: Double, y: Double, width: Double) {
    let path = NSBezierPath()
    path.move(to: point(x, y))
    path.curve(to: point(x + width * 0.4, y - width * 0.2), controlPoint1: point(x + width * 0.08, y - width * 0.16), controlPoint2: point(x + width * 0.22, y - width * 0.08))
    path.curve(to: point(x + width * 0.75, y - width * 0.12), controlPoint1: point(x + width * 0.52, y - width * 0.34), controlPoint2: point(x + width * 0.62, y - width * 0.12))
    path.curve(to: point(x + width, y), controlPoint1: point(x + width * 0.88, y - width * 0.14), controlPoint2: point(x + width * 0.96, y - width * 0.1))
    path.close()
    fill(path, cloud)
}

func drawMountain(x: Double, top: Double, half: Double) {
    let base = 345.0, slope = (base - top) / half
    fill(polygon([point(x - half, base), point(x, top), point(x + half, base)]), mountain)
    grain(in: polygon([point(x - half, base), point(x, top), point(x + half * 0.15, base)]), mountainGrain, count: 2600)
    let edge = 15.0
    fill(polygon([point(x, top), point(x + edge, top + edge * slope), point(x + edge * 0.35, top + edge * slope * 0.7), point(x - edge * 0.1, top + edge * slope * 1.15), point(x - edge * 0.5, top + edge * slope * 0.75), point(x - edge, top + edge * slope)]), snow)
}

func drawHill(_ color: NSColor, left: Double, middle: Double, right: Double) {
    let path = NSBezierPath()
    path.move(to: point(0, left))
    path.curve(to: point(size.width, right), controlPoint1: point(220, middle), controlPoint2: point(440, middle))
    path.line(to: point(size.width, size.height))
    path.line(to: point(0, size.height))
    path.close()
    fill(path, color)
}

func drawTree(x: Double, ground: Double, height: Double, color: NSColor) {
    fill(NSBezierPath(rect: box(x - height * 0.035, ground - height * 0.3, height * 0.07, height * 0.3)), trunk)
    let crown = NSBezierPath(), top = ground - height, bottom = ground - height * 0.17
    crown.move(to: point(x, top))
    crown.curve(to: point(x, bottom), controlPoint1: point(x + height * 0.36, top + height * 0.28), controlPoint2: point(x + height * 0.34, bottom))
    crown.curve(to: point(x, top), controlPoint1: point(x - height * 0.34, bottom), controlPoint2: point(x - height * 0.36, top + height * 0.28))
    fill(crown, color)
    grass.setStroke()
    for row in 0..<4 {
        let y = top + height * (0.34 + 0.11 * Double(row)), line = NSBezierPath()
        line.lineWidth = 1
        line.lineCapStyle = .round
        line.move(to: point(x + height * 0.02, y + height * 0.06))
        line.line(to: point(x + height * 0.13, y))
        line.stroke()
    }
}

func drawHouse(x: Double, ground: Double) {
    fill(NSBezierPath(rect: box(x + 14, ground - 69, 9, 22)), chimney)
    fill(NSBezierPath(rect: box(x - 27, ground - 38, 54, 38)), wall)
    fill(polygon([point(x - 35, ground - 36), point(x - 22, ground - 61), point(x + 22, ground - 61), point(x + 35, ground - 36)]), roof)
    fill(NSBezierPath(rect: box(x - 21, ground - 28, 10, 10)), window)
    fill(NSBezierPath(rect: box(x + 11, ground - 28, 10, 10)), window)
    fill(NSBezierPath(rect: box(x - 6.5, ground - 24, 13, 24)), blue)
    fill(disc(x + 3.5, ground - 11, 1.3), window)
}

func font(_ points: Double, _ weight: NSFont.Weight) -> NSFont {
    let plain = NSFont.systemFont(ofSize: points, weight: weight)
    return plain.fontDescriptor.withDesign(.rounded).flatMap { NSFont(descriptor: $0, size: points) } ?? plain
}

func text(_ words: String, x: Double, y: Double, size points: Double, weight: NSFont.Weight = .medium, color: NSColor) {
    NSAttributedString(string: words, attributes: [.font: font(points, weight), .foregroundColor: color]).draw(at: point(x, y))
}

func step(_ number: Int, _ title: String, y: Double, circle: NSColor, digit: NSColor, color: NSColor) {
    fill(disc(58, y + 14, 15), circle)
    let sign = NSAttributedString(string: String(number), attributes: [.font: font(17, .heavy), .foregroundColor: digit])
    sign.draw(at: point(58 - sign.size().width / 2, y + 14 - sign.size().height / 2))
    text(title, x: 88, y: y + 1, size: 21, weight: .bold, color: color)
}

fill(NSBezierPath(rect: NSRect(origin: .zero, size: size)), sky)
drawCloud(x: 520, y: 62, width: 104)
drawCloud(x: 372, y: 84, width: 60)
fill(disc(330, 252, 42), sun)
drawMountain(x: 60, top: 248, half: 120)
drawMountain(x: 232, top: 256, half: 90)
drawMountain(x: 430, top: 252, half: 95)
drawMountain(x: 610, top: 244, half: 125)
drawHill(farHill, left: 322, middle: 292, right: 318)
for x in stride(from: 12.0, to: 650, by: 13) where abs(x - 330) > 50 {
    let line = NSBezierPath(), y = 326 + random(-4...4)
    line.lineWidth = 1.2
    line.lineCapStyle = .round
    line.move(to: point(x, y))
    line.line(to: point(x + 4, y - 9))
    blade.setStroke()
    line.stroke()
}
drawHill(nearHill, left: 356, middle: 326, right: 352)
drawTree(x: 128, ground: 345, height: 74, color: leaves)
drawTree(x: 158, ground: 342, height: 50, color: leavesLight)
drawTree(x: 508, ground: 343, height: 54, color: leavesLight)
drawTree(x: 542, ground: 346, height: 80, color: leaves)
drawHouse(x: 330, ground: 337)
for (x, y) in [(14.0, 368.0), (196, 356), (404, 358), (588, 374), (566, 430), (600, 500), (390, 490), (12, 536), (540, 586), (450, 592)] {
    dash(x: x, y: y, length: 52, color: grass)
}

step(1, "Drag Drawslop to Applications", y: 24, circle: sun, digit: cream, color: ink)
chalk(blue, width: 11, thinStart: true) { point(270 + 120 * $0, 152 - 16 * sin($0 * .pi)) }
chalk(blue, width: 9, thinStart: false) { point(392 - 22 * $0, 153 - 17 * $0) }
chalk(blue, width: 9, thinStart: false) { point(392 - 25 * $0, 153 + 10 * $0) }

step(2, "Open it, then click Done", y: 376, circle: window, digit: ink, color: cream)
step(3, "Open System Settings → Privacy & Security", y: 424, circle: window, digit: ink, color: cream)
step(4, "Click Open Anyway", y: 472, circle: window, digit: ink, color: cream)
text("Apple has not checked this app, as that costs $99 a year.", x: 88, y: 526, size: 14, color: paleGreen)
text("Only open it if it came from drawslop.pages.dev.", x: 88, y: 546, size: 14, color: paleGreen)

try! bitmap.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: out))
