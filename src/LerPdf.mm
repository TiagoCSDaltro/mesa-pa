// Palavras do PDF com a posicao de cada uma, pelo PDFKit do proprio macOS.
#import <PDFKit/PDFKit.h>
#include "LerRoteiro.h"
namespace roteiro
{
bool palavrasDoPdf (const J::File& f, std::vector<Palavra>& v, J::String& erro)
{
    @autoreleasepool
    {
        PDFDocument* d = [[[PDFDocument alloc] initWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: f.getFullPathName().toRawUTF8()]]] autorelease]; if (d == nil) { erro = J::String::fromUTF8 ("Não consegui abrir este PDF."); return false; } if ([d isLocked]) { erro = J::String::fromUTF8 ("Este PDF tem senha."); return false; }
        NSCharacterSet* br = [NSCharacterSet whitespaceAndNewlineCharacterSet]; const int np = (int) MIN ([d pageCount], (NSUInteger) 12);
        for (int p = 0; p < np; ++p)
        {
            PDFPage* pg = [d pageAtIndex: (NSUInteger) p]; NSString* s = [pg string]; if (s == nil) continue; const CGFloat H = CGRectGetMaxY ([pg boundsForBox: kPDFDisplayBoxCropBox]); const NSUInteger n = MIN ([s length], (NSUInteger) 20000);
            for (NSUInteger i = 0; i < n;) { while (i < n && [br characterIsMember: [s characterAtIndex: i]]) ++i; NSUInteger j = i; while (j < n && ! [br characterIsMember: [s characterAtIndex: j]]) ++j; if (j > i) { const NSRange r = NSMakeRange (i, j - i); PDFSelection* q = [pg selectionForRange: r]; const CGRect b = q != nil ? NSRectToCGRect ([q boundsForPage: pg]) : CGRectZero; if (b.size.width > 0 && b.size.height > 0) v.push_back ({ J::String::fromUTF8 ([[s substringWithRange: r] UTF8String]), (float) CGRectGetMinX (b), (float) (H - CGRectGetMaxY (b)), (float) CGRectGetMaxX (b), (float) (H - CGRectGetMinY (b)), p }); } i = j; }
        }
    }
    if (v.empty()) { erro = J::String::fromUTF8 ("Este PDF não tem texto: deve ser uma foto ou um print."); return false; } return true;
}
}
