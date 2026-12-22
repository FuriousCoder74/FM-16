// Offline conversion only. All interaction and page navigation run on Gemini.
import AppKit
import CoreGraphics
import CoreText

let pdf = CGPDFDocument(URL(fileURLWithPath: CommandLine.arguments[1]) as CFURL)!
precondition(pdf.numberOfPages == 10)
let dir = URL(fileURLWithPath: CommandLine.arguments[2])
func write(_ name: String, _ data: Data) throws {
    try data.write(to: dir.appendingPathComponent(name))
}
func rgb(_ value: Int) -> CGColor {
    CGColor(red: CGFloat(value >> 16)/255, green: CGFloat(value >> 8 & 255)/255,
            blue: CGFloat(value & 255)/255, alpha: 1)
}
func render(_ w: Int, _ h: Int, _ draw: (CGContext)->Void) -> [UInt8] {
    var bytes = [UInt8](repeating: 255, count: w*h*4)
    bytes.withUnsafeMutableBytes { raw in
        let c = CGContext(data: raw.baseAddress, width:w, height:h, bitsPerComponent:8,
            bytesPerRow:w*4, space:CGColorSpace(name:CGColorSpace.sRGB)!,
            bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
        c.interpolationQuality = .high
        draw(c)
    }
    return bytes
}
func label(_ c: CGContext,_ text:String,_ font:String,_ size:CGFloat,_ x:CGFloat,_ y:CGFloat,_ color:Int) {
    let attr = NSAttributedString(string:text, attributes:[
        .font:NSFont(name:font,size:size)!, .foregroundColor:NSColor(cgColor:rgb(color))!])
    c.textPosition = CGPoint(x:x,y:y)
    CTLineDraw(CTLineCreateWithAttributedString(attr),c)
}
func page(_ c: CGContext,_ i:Int,_ x:CGFloat,_ y:CGFloat,_ w:CGFloat,_ h:CGFloat) {
    let p = pdf.page(at:i)!
    c.saveGState()
    c.concatenate(p.getDrawingTransform(.mediaBox, rect:CGRect(x:x,y:y,width:w,height:h),
        rotate:0,preserveAspectRatio:true))
    c.drawPDFPage(p)
    c.restoreGState()
}
var font = Data()
for style in 0...3 {
    for ascii in 0..<128 {
        let pixels = render(8,16) { c in
            c.setFillColor(rgb(0))
            c.fill(CGRect(x:0,y:0,width:8,height:16))
            if ascii>=32 && ascii<127 {
                label(c,String(UnicodeScalar(ascii)!),style & 2 != 0 ? "Menlo-Bold":"Menlo",13,0,4,0xffffff)
            }
        }
        for i in 0..<128 {
            let v = pixels[i*4]
            font.append(style & 1 != 0 ? 255-v : v)
        }
    }
}
try write("font.img",font)
var menu = Data()
for selection in 0...2 {
    let pixels = render(640,400) { c in
        func box(_ x:Int,_ y:Int,_ w:Int,_ h:Int,_ color:Int) {
            c.setFillColor(rgb(color))
            c.fill(CGRect(x:x,y:y,width:w,height:h))
        }
        box(0,0,640,400,0x090f1d)
        box(28,353,584,1,0x284460)
        box(28,44,584,1,0x284460)
        label(c,"AYRIA PRIME 6    /    COLONIZATION FLIGHT", "Menlo-Bold",12,28,368,0x79e4d5)
        label(c,"FM-16", "Menlo-Bold",12,574,368,0x79e4d5)
        // The spacecraft and planet are from the supplied cover.
        c.saveGState()
        c.clip(to:CGRect(x:342,y:112,width:270,height:200))
        page(c,1,292,-98,366,475)
        c.restoreGState()
        label(c,"Splashdown","AvenirNext-Heavy",45,26,277,0xf8f4ea)
        label(c,"an Interactive Text Adventure","AvenirNext-Medium",18,29,248,0xa0bfd8)
        for (item,title) in ["Play Splashdown","Read Manual","Exit"].enumerated() {
            let y=178-47*item
            let active=selection==item
            box(28,y,280,39,active ? 0x80e7d7:0x152337)
            label(c,"0\(item+1)","Menlo-Bold",13,43,CGFloat(y+14),active ? 0x165558:0x79e4d5)
            label(c,title,"AvenirNext-DemiBold",18,84,CGFloat(y+13),active ? 0x08182a:0xfaf8f4)
        }
        label(c,"BY PAUL J. FURIO    /    2004","Menlo",12,350,88,0xacc2da)
        label(c,"1-3   SELECT     UP / DOWN   MOVE     RETURN   OPEN     ESC   BACK","Menlo",13,28,18,0xb7cee5)
    }
    for i in stride(from:0,to:pixels.count,by:4) {
        let p = UInt16(pixels[i]>>3)<<11 | UInt16(pixels[i+1]>>2)<<5 | UInt16(pixels[i+2]>>3)
        menu.append(UInt8(truncatingIfNeeded:p))
        menu.append(UInt8(p>>8))
    }
}
try write("menu.img",menu)
// One overview and two overlapping reading columns. Reserve 32 grays
// for antialiased type, then a 6 x 6 x 6 color cube.
var manual = Data()
for i in 1...10 {
    for pane in 0...2 {
        let h = pane==0 ? 800:1440
        let pixels = render(640,h) { c in
            let w:CGFloat = pane==0 ? 640:1112
            c.saveGState()
            // Core Graphics centers the unscaled page when a larger
            // destination is requested. Scale the context explicitly.
            c.translateBy(x:pane==2 ? 640-w:0,y:0)
            let scale = CGFloat(h)/800
            c.scaleBy(x:scale,y:scale)
            page(c,i,0,0,w/scale,800)
            c.restoreGState()
            let title = String(format:"%02d / 10   ",i) + ["PAGE ","LEFT ","RIGHT"][pane]
            c.setFillColor(rgb(0x102238))
            c.fill(CGRect(x:0,y:h-30,width:640,height:30))
            label(c,title+"   ARROWS   PAGE / SCROLL     Z   ZOOM     SPACE   MORE     ESC   MENU",
                  "Menlo-Bold",12,14,CGFloat(h-19),0xffffff)
        }
        for j in stride(from:0,to:pixels.count,by:4) {
            let r=Int(pixels[j]),g=Int(pixels[j+1]),b=Int(pixels[j+2])
            let k = max(r,g,b)-min(r,g,b)<14 ? g>>3 : 32+((r+25)/51)*36+((g+25)/51)*6+(b+25)/51
            manual.append(UInt8(k))
        }
    }
}
try write("manual.img",manual)
