#include "Encaixe.h"
#import <AppKit/AppKit.h>
#include <dlfcn.h>
@interface FolhaRackLive : NSView @end
@implementation FolhaRackLive
- (BOOL) isFlipped { return YES; }
@end

Encaixe::Encaixe (std::unique_ptr<juce::AudioProcessorEditor> e) : ed (std::move (e))
{
    auto* f = [[FolhaRackLive alloc] initWithFrame: NSMakeRect (0, 0, ed->getWidth(), ed->getHeight())]; auto* s = [[NSScrollView alloc] initWithFrame: NSMakeRect (0, 0, ed->getWidth(), ed->getHeight())];
    s.drawsBackground = NO; s.borderType = NSNoBorder; s.hasVerticalScroller = NO; s.hasHorizontalScroller = NO; s.horizontalScrollElasticity = NSScrollElasticityNone; s.verticalScrollElasticity = NSScrollElasticityNone; s.automaticallyAdjustsContentInsets = NO; s.allowsMagnification = YES; s.documentView = f; if (@available (macOS 14, *)) s.clipsToBounds = YES;
    rolo = s; folha = f; addAndMakeVisible (nativa); nativa.setView (s);
    ed->setTopLeftPosition (0, 0); ed->addToDesktop (0, f); ed->setVisible (true); ed->addComponentListener (this);
}
Encaixe::~Encaixe()
{
    ed->removeComponentListener (this); ed->setVisible (false); ed->removeFromDesktop(); ed.reset(); nativa.setView (nullptr);
    auto* s = (NSScrollView*) rolo; s.documentView = nil; [s release]; [(NSView*) folha release];
}
void Encaixe::resized() { nativa.setBounds (getLocalBounds()); }
void Encaixe::componentMovedOrResized (juce::Component&, bool, bool t) { if (t && ! mexendo) caber (onde); }
void Encaixe::caber (juce::Rectangle<int> a)
{
    onde = a; if (a.isEmpty()) return; const juce::ScopedValueSetter<bool> g (mexendo, true); auto* s = (NSScrollView*) rolo; auto* f = (NSView*) folha; const double w = std::max (1, ed->getWidth()), h = std::max (1, ed->getHeight()); z = juce::jmin (1.0, a.getWidth() / w, a.getHeight() / h);
    setBounds (a.withSizeKeepingCentre ((int) std::floor (w * z), (int) std::floor (h * z)));
    [f setFrame: NSMakeRect (0, 0, w, h)]; s.minMagnification = std::min (z, (double) s.minMagnification); s.maxMagnification = std::max (z, (double) s.maxMagnification); s.magnification = z; s.minMagnification = z; s.maxMagnification = z; [f scrollPoint: NSZeroPoint]; if (ed->getPosition() != juce::Point<int>()) ed->setTopLeftPosition (0, 0);
}
static juce::Image daRep (NSBitmapImageRep* r) { if (r == nil) return {}; NSData* d = [r representationUsingType: NSBitmapImageFileTypePNG properties: @{}]; return d == nil ? juce::Image() : juce::ImageFileFormat::loadFrom ([d bytes], (size_t) [d length]); }
juce::Image Encaixe::fotoDaJanela (void* v)
{
    @autoreleasepool
    {
        auto* view = (NSView*) v; if (view == nil || view.window == nil) return {}; using F = CGImageRef (*) (CGRect, uint32_t, uint32_t, uint32_t); static auto fn = (F) dlsym (RTLD_DEFAULT, "CGWindowListCreateImage"); if (fn == nullptr) return {};
        CGImageRef im = fn (CGRectNull, 1u << 3, (uint32_t) view.window.windowNumber, 1u | (1u << 3)); if (im == nullptr) return {}; const double e = (double) CGImageGetWidth (im) / std::max (1.0, (double) view.window.frame.size.width); const NSRect r = [view convertRect: view.visibleRect toView: nil];
        CGImageRef c = CGImageCreateWithImageInRect (im, CGRectMake (r.origin.x * e, (view.window.frame.size.height - NSMaxY (r)) * e, r.size.width * e, r.size.height * e)); CGImageRelease (im); if (c == nullptr) return {}; auto* rep = [[[NSBitmapImageRep alloc] initWithCGImage: c] autorelease]; CGImageRelease (c); return daRep (rep);
    }
}
juce::Image Encaixe::foto() { return fotoDaJanela (rolo); }
Encaixe::Alvo Encaixe::alvo() { return { rolo, {}, ed.get() }; }
static NSRect parteDe (const Encaixe::Alvo& a) { auto* v = (NSView*) a.view; if (a.parte.isEmpty()) return v.bounds; const double y = v.isFlipped ? a.parte.getY() : v.bounds.size.height - a.parte.getBottom(); return NSMakeRect (a.parte.getX(), y, a.parte.getWidth(), a.parte.getHeight()); }
bool Encaixe::quadro (const Alvo& a, int lm, juce::MemoryBlock& jpg, int& w, int& h)
{
    @autoreleasepool
    {
        auto* v = (NSView*) a.view; if (v == nil || v.window == nil) return false; using F = CGImageRef (*) (CGRect, uint32_t, uint32_t, uint32_t); static auto fn = (F) dlsym (RTLD_DEFAULT, "CGWindowListCreateImage"); if (fn == nullptr) return false;
        CGImageRef im = fn (CGRectNull, 1u << 3, (uint32_t) v.window.windowNumber, 1u | (1u << 3)); if (im == nullptr) return false; const double e = (double) CGImageGetWidth (im) / std::max (1.0, (double) v.window.frame.size.width); const NSRect r = [v convertRect: parteDe (a) toView: nil];
        CGImageRef c = CGImageCreateWithImageInRect (im, CGRectMake (r.origin.x * e, (v.window.frame.size.height - NSMaxY (r)) * e, r.size.width * e, r.size.height * e)); CGImageRelease (im); if (c == nullptr) return false;
        const double k = std::min (1.0, (double) lm / std::max<size_t> (1, CGImageGetWidth (c))); w = std::max (1, (int) (CGImageGetWidth (c) * k)); h = std::max (1, (int) (CGImageGetHeight (c) * k)); CGColorSpaceRef cs = CGColorSpaceCreateWithName (kCGColorSpaceSRGB); CGContextRef x = CGBitmapContextCreate (nullptr, (size_t) w, (size_t) h, 8, 0, cs, (uint32_t) kCGImageAlphaNoneSkipLast); CGColorSpaceRelease (cs); if (x == nullptr) { CGImageRelease (c); return false; }
        CGContextSetInterpolationQuality (x, kCGInterpolationMedium); CGContextDrawImage (x, CGRectMake (0, 0, w, h), c); CGImageRelease (c); CGImageRef m = CGBitmapContextCreateImage (x); CGContextRelease (x); if (m == nullptr) return false; auto* rep = [[[NSBitmapImageRep alloc] initWithCGImage: m] autorelease]; CGImageRelease (m);
        NSData* d = [rep representationUsingType: NSBitmapImageFileTypeJPEG properties: @{ NSImageCompressionFactor: @0.62 }]; if (d == nil) return false; jpg.replaceAll ([d bytes], (size_t) [d length]); return true;
    }
}
void Encaixe::toque (const Alvo& a, double x, double y, int fase)
{
    @autoreleasepool
    {
        auto* v = (NSView*) a.view; if (v == nil || v.window == nil) return; const NSRect r = parteDe (a); static int num = 5000; static NSTimeInterval antes = 0; static NSPoint onde; static NSInteger vezes = 1; const double yy = v.isFlipped ? r.origin.y + y * r.size.height : NSMaxY (r) - y * r.size.height;
        const NSPoint p = [v convertPoint: NSMakePoint (r.origin.x + x * r.size.width, yy) toView: nil]; const NSTimeInterval t = [[NSProcessInfo processInfo] systemUptime]; if (fase == 0) { ++num; vezes = t - antes < .35 && std::abs (p.x - onde.x) < 8 && std::abs (p.y - onde.y) < 8 ? 2 : 1; antes = t; onde = p; }
        NSEvent* e = [NSEvent mouseEventWithType: fase == 0 ? NSEventTypeLeftMouseDown : fase == 1 ? NSEventTypeLeftMouseDragged : NSEventTypeLeftMouseUp location: p modifierFlags: 0 timestamp: t windowNumber: v.window.windowNumber context: nil eventNumber: num clickCount: vezes pressure: fase == 2 ? 0.f : 1.f]; [NSApp postEvent: e atStart: NO];
    }
}
juce::String Encaixe::conferir()
{
    auto* s = (NSScrollView*) rolo; auto* f = (NSView*) folha; if (s.window == nil) return "sem janela"; const NSRect v = [s convertRect: s.bounds toView: nil]; const NSPoint meio = NSMakePoint (NSMidX (v), NSMidY (v)), canto = NSMakePoint (NSMaxX (v) - 2, NSMinY (v) + 2);
    const NSPoint c = [f convertPoint: canto fromView: nil]; if (std::abs (c.x - ed->getWidth()) > 8 || std::abs (c.y - ed->getHeight()) > 8) return "canto em " + juce::String (c.x) + "," + juce::String (c.y) + " de " + juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight());
    auto* fr = s.window.contentView.superview; NSView* h = [fr hitTest: [fr convertPoint: meio fromView: nil]]; if (h == nil || ! [h isDescendantOf: f]) return "o mouse nao chega no plugin"; return {};
}
