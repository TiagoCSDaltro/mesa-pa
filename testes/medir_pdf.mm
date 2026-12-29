#import <PDFKit/PDFKit.h>
#include <cstdio>
int main (int, char** a) { @autoreleasepool { PDFDocument* d = [[PDFDocument alloc] initWithURL: [NSURL fileURLWithPath: @(a[1])]]; NSCharacterSet* br = [NSCharacterSet whitespaceAndNewlineCharacterSet];
 for (NSUInteger p = 0; p < [d pageCount]; ++p) { PDFPage* pg = [d pageAtIndex: p]; NSString* s = [pg string]; const CGFloat H = CGRectGetMaxY ([pg boundsForBox: kPDFDisplayBoxCropBox]); const NSUInteger n = [s length];
 for (NSUInteger i = 0; i < n;) { while (i < n && [br characterIsMember: [s characterAtIndex: i]]) ++i; NSUInteger j = i; while (j < n && ! [br characterIsMember: [s characterAtIndex: j]]) ++j; if (j > i) { NSRange r = NSMakeRange (i, j - i); CGRect b = NSRectToCGRect ([[pg selectionForRange: r] boundsForPage: pg]); printf ("%s|%.1f|%.1f|%.1f|%.1f|%d\n", [[s substringWithRange: r] UTF8String], CGRectGetMinX (b), H - CGRectGetMaxY (b), CGRectGetMaxX (b), H - CGRectGetMinY (b), (int) p); } i = j; } } } }
