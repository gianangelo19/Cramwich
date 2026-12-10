// Makes every app icon from the Cramwich logo (a sandwich on a white square).
//   swift Tools/make_icons.swift <logo.png> <out dir>
// Writes into <out dir>:
//   cutout_<n>.png     the sandwich alone on a clear background, square, n = 16 ... 1024
//   tile_<n>.png       the sandwich on a rounded white tile, the shape a Mac icon has, n = 16 ... 1024
//   Application.ico    the cut-out sandwich at 16 ... 256, for the Windows .exe
// Tools/make_icons.sh runs this and copies the results into Build/ and Content/.
import AppKit
import CoreGraphics
import Foundation

let args = CommandLine.arguments
guard args.count == 3 else {
    FileHandle.standardError.write("usage: make_icons.swift <logo.png> <out dir>\n".data(using: .utf8)!)
    exit(2)
}
let outDir = URL(fileURLWithPath: args[2])
try? FileManager.default.createDirectory(at: outDir, withIntermediateDirectories: true)

guard let src = NSImage(contentsOfFile: args[1])?.cgImage(forProposedRect: nil, context: nil, hints: nil) else {
    FileHandle.standardError.write("can't read \(args[1])\n".data(using: .utf8)!)
    exit(1)
}
let W = src.width, H = src.height
let rgb = CGColorSpace(name: CGColorSpace.sRGB)!

func context(_ w: Int, _ h: Int) -> CGContext {
    let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: rgb,
                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.interpolationQuality = .high
    return c
}

// ---- 1. lift the sandwich off its white background
// The white that touches the border is background. Along the sandwich's edge, the pale pixels are part sandwich
// and part white; each gets the alpha that undoes that mix (colour over white: C = a*F + (1 - a)).
let srcCtx = context(W, H)
srcCtx.draw(src, in: CGRect(x: 0, y: 0, width: W, height: H))
let px = srcCtx.data!.bindMemory(to: UInt8.self, capacity: W * H * 4)
func white(_ i: Int) -> Double { Double(min(px[i * 4], px[i * 4 + 1], px[i * 4 + 2])) / 255.0 }

var bg = [Bool](repeating: false, count: W * H)
var stack: [Int] = []
for x in 0..<W { stack.append(x); stack.append((H - 1) * W + x) }
for y in 0..<H { stack.append(y * W); stack.append(y * W + W - 1) }
while let i = stack.popLast() {
    if bg[i] || white(i) < 0.90 { continue }
    bg[i] = true
    let x = i % W, y = i / W
    if x > 0 { stack.append(i - 1) }
    if x < W - 1 { stack.append(i + 1) }
    if y > 0 { stack.append(i - W) }
    if y < H - 1 { stack.append(i + W) }
}
// the edge band: background, and the sandwich pixels within 2 px of it
var band = bg
for _ in 0..<2 {
    var grown = band
    for y in 1..<(H - 1) {
        for x in 1..<(W - 1) {
            let i = y * W + x
            if !band[i] && (band[i - 1] || band[i + 1] || band[i - W] || band[i + W]) { grown[i] = true }
        }
    }
    band = grown
}
var minX = W, minY = H, maxX = 0, maxY = 0
for i in 0..<(W * H) {
    var a = 1.0
    if band[i] {
        a = max(0, min(1, (0.97 - white(i)) / 0.27))
    }
    // premultiplied: a*F = C - (1 - a)
    for c in 0..<3 {
        let C = Double(px[i * 4 + c]) / 255.0
        px[i * 4 + c] = UInt8(max(0, min(a, C - (1 - a))) * 255.0 + 0.5)
    }
    px[i * 4 + 3] = UInt8(a * 255.0 + 0.5)
    if a > 0.02 {
        let x = i % W, y = i / W
        minX = min(minX, x); maxX = max(maxX, x); minY = min(minY, y); maxY = max(maxY, y)
    }
}
// CG's bitmap rows run top-down in memory, the crop rect too
let sandwich = srcCtx.makeImage()!.cropping(to: CGRect(x: minX, y: minY, width: maxX - minX + 1, height: maxY - minY + 1))!
let aspect = Double(sandwich.width) / Double(sandwich.height)

func fit(_ box: CGRect) -> CGRect {
    var w = box.width, h = box.height
    if w / h > CGFloat(aspect) { w = h * CGFloat(aspect) } else { h = w / CGFloat(aspect) }
    return CGRect(x: box.midX - w / 2, y: box.midY - h / 2, width: w, height: h)
}

// ---- 2. the two looks, at any size
func cutout(_ n: Int) -> CGImage {
    let c = context(n, n)
    let m = CGFloat(n) * 0.03
    c.draw(sandwich, in: fit(CGRect(x: m, y: m, width: CGFloat(n) - 2 * m, height: CGFloat(n) - 2 * m)))
    return c.makeImage()!
}

func tile(_ n: Int) -> CGImage {
    // Apple's icon grid: an 824 tile on a 1024 canvas, corners about 185, a soft shadow under it
    let s = CGFloat(n) / 1024.0
    let c = context(n, n)
    let body = CGRect(x: 100 * s, y: 100 * s, width: 824 * s, height: 824 * s)
    let shape = CGPath(roundedRect: body, cornerWidth: 185 * s, cornerHeight: 185 * s, transform: nil)
    c.saveGState()
    c.setShadow(offset: CGSize(width: 0, height: -10 * s), blur: 24 * s, color: CGColor(gray: 0, alpha: 0.28))
    c.addPath(shape)
    c.setFillColor(CGColor(gray: 1, alpha: 1))
    c.fillPath()
    c.restoreGState()
    c.saveGState()
    c.addPath(shape)
    c.clip()
    let g = CGGradient(colorsSpace: rgb, colors: [CGColor(srgbRed: 1, green: 1, blue: 1, alpha: 1),
                                                  CGColor(srgbRed: 0.95, green: 0.93, blue: 0.9, alpha: 1)] as CFArray,
                       locations: [0, 1])!
    c.drawLinearGradient(g, start: CGPoint(x: 0, y: body.maxY), end: CGPoint(x: 0, y: body.minY), options: [])
    c.draw(sandwich, in: fit(body.insetBy(dx: body.width * 0.1, dy: body.height * 0.1)))
    c.restoreGState()
    return c.makeImage()!
}

func png(_ img: CGImage) -> Data {
    NSBitmapImageRep(cgImage: img).representation(using: .png, properties: [:])!
}

for n in [16, 24, 32, 48, 64, 128, 256, 512, 1024] {
    try! png(cutout(n)).write(to: outDir.appendingPathComponent("cutout_\(n).png"))
    try! png(tile(n)).write(to: outDir.appendingPathComponent("tile_\(n).png"))
}

// ---- 3. Application.ico: 256 as PNG, the smaller sizes as 32-bit bitmaps (straight alpha, rows bottom-up)
func bmpEntry(_ img: CGImage) -> Data {
    let n = img.width
    let c = context(n, n)
    c.draw(img, in: CGRect(x: 0, y: 0, width: n, height: n))
    let p = c.data!.bindMemory(to: UInt8.self, capacity: n * n * 4)
    var d = Data()
    func u32(_ v: UInt32) { withUnsafeBytes(of: v.littleEndian) { d.append(contentsOf: $0) } }
    func u16(_ v: UInt16) { withUnsafeBytes(of: v.littleEndian) { d.append(contentsOf: $0) } }
    u32(40); u32(UInt32(n)); u32(UInt32(n * 2)); u16(1); u16(32); u32(0); u32(0); u32(0); u32(0); u32(0); u32(0)
    for row in (0..<n).reversed() {
        for x in 0..<n {
            let i = (row * n + x) * 4
            let a = p[i + 3]
            func un(_ v: UInt8) -> UInt8 { a == 0 ? 0 : UInt8(min(255, (Int(v) * 255 + Int(a) / 2) / Int(a))) }
            d.append(contentsOf: [un(p[i + 2]), un(p[i + 1]), un(p[i]), a])
        }
    }
    // the AND mask, all clear (the alpha channel decides); each row padded to 4 bytes
    let maskRow = ((n + 31) / 32) * 4
    d.append(Data(count: maskRow * n))
    return d
}
let sizes = [16, 24, 32, 48, 64, 128, 256]
let entries: [Data] = sizes.map { $0 == 256 ? png(cutout($0)) : bmpEntry(cutout($0)) }
var ico = Data()
func icoU16(_ v: UInt16) { withUnsafeBytes(of: v.littleEndian) { ico.append(contentsOf: $0) } }
func icoU32(_ v: UInt32) { withUnsafeBytes(of: v.littleEndian) { ico.append(contentsOf: $0) } }
icoU16(0); icoU16(1); icoU16(UInt16(sizes.count))
var offset = 6 + 16 * sizes.count
for (k, n) in sizes.enumerated() {
    ico.append(UInt8(n == 256 ? 0 : n)); ico.append(UInt8(n == 256 ? 0 : n)); ico.append(0); ico.append(0)
    icoU16(1); icoU16(32); icoU32(UInt32(entries[k].count)); icoU32(UInt32(offset))
    offset += entries[k].count
}
for e in entries { ico.append(e) }
try! ico.write(to: outDir.appendingPathComponent("Application.ico"))
print("icons written to \(outDir.path)")
