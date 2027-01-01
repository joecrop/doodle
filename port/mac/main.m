/* h1 on a Mac: the core in a window, played with the computer's keyboard or the mouse, with sound.
 * Build and start it with tools/play_mac.sh. The keys are listed in the window. */
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#include "../../core/h1.h"

static const char *const BTN[H1_NBTN] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
/* the panel's keys from F3; the C over it is A on the computer's keyboard */
static const struct { char c; int key; } MAP[] = {
    {'z', 0}, {'x', 2}, {'c', 4}, {'v', 6}, {'a', 7}, {'w', 8}, {'s', 9}, {'e', 10}, {'d', 11}, {'f', 12}, {'t', 13}, {'g', 14},
    {'y', 15}, {'h', 16}, {'u', 17}, {'j', 18}, {'k', 19}, {'o', 20}, {'l', 21}, {'p', 22}, {';', 23}, {'\'', 24}};
#define NMAP ((int)(sizeof MAP / sizeof MAP[0]))
#define SCR 480.0
#define PANEL 300.0
#define KEYH 130.0

static void audio(void *user, AudioQueueRef q, AudioQueueBufferRef b)
{
    static int32_t mix[512 * 2];
    int16_t *out = (int16_t *)b->mAudioData;
    int i;
    (void)user;
    h1_render(mix, 512);
    for (i = 0; i < 1024; i++) {
        int32_t s = mix[i] >> 8;
        out[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
    }
    b->mAudioDataByteSize = 1024 * 2;
    AudioQueueEnqueueBuffer(q, b, 0, NULL);
}

static int black(int k) { int p = (k + 5) % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }

@interface Panel : NSView { int mkey, mbtn, menc; double acc[H1_NENC]; uint8_t held[H1_NKEYS]; }
- (void)letGo;
@end
@implementation Panel
- (id)initWithFrame:(NSRect)r { if ((self = [super initWithFrame:r])) mkey = mbtn = menc = -1; return self; }
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (NSRect)keyRect:(int)k
{
    double w = (SCR + PANEL) / 16.0;
    int i, n = 0;
    for (i = 0; i < k; i++) n += !black(i);
    return black(k) ? NSMakeRect(n * w - w * 0.3, SCR, w * 0.6, KEYH * 0.6) : NSMakeRect(n * w, SCR, w, KEYH);
}
- (NSRect)btnRect:(int)b { return NSMakeRect(SCR + 14 + (b % 4) * 70, 262 + (b / 4) * 34, 64, 28); }
- (NSRect)encRect:(int)e { return NSMakeRect(SCR + 14 + (e % 4) * 70, 12 + (e / 4) * 70, 64, 62); }
- (void)text:(const char *)s at:(NSRect)r size:(double)z color:(NSColor *)c
{
    NSMutableParagraphStyle *p = [[NSMutableParagraphStyle alloc] init];
    p.alignment = NSTextAlignmentCenter;
    [[NSString stringWithUTF8String:s] drawInRect:r withAttributes:@{NSFontAttributeName : [NSFont systemFontOfSize:z],
        NSForegroundColorAttributeName : c, NSParagraphStyleAttributeName : p}];
}
- (void)drawRect:(NSRect)dirty
{
    static uint32_t px[240 * 240];
    const uint8_t *fb = h1_framebuffer();
    const uint16_t *pal = h1_palette();
    uint32_t lit = h1_key_leds(), mid = h1_key_mid(), bl = h1_button_leds();
    int i, pass;
    CGContextRef g = NSGraphicsContext.currentContext.CGContext;
    (void)dirty;
    [[NSColor colorWithWhite:0.11 alpha:1] set];
    NSRectFill(self.bounds);
    for (i = 0; i < 240 * 240; i++) {
        uint32_t c = pal[fb[i]];
        px[i] = 0xFF000000u | ((c >> 11 & 31) * 255 / 31) << 16 | ((c >> 5 & 63) * 255 / 63) << 8 | (c & 31) * 255 / 31;
    }
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef bm = CGBitmapContextCreate(px, 240, 240, 8, 960, cs, (uint32_t)kCGImageAlphaNoneSkipFirst | (uint32_t)kCGBitmapByteOrder32Little);
    CGImageRef im = CGBitmapContextCreateImage(bm);
    CGContextSaveGState(g);
    CGContextSetInterpolationQuality(g, kCGInterpolationNone);
    CGContextTranslateCTM(g, 0, SCR);
    CGContextScaleCTM(g, 1, -1);
    CGContextDrawImage(g, CGRectMake(0, 0, SCR, SCR), im);
    CGContextRestoreGState(g);
    CGImageRelease(im);
    CGContextRelease(bm);
    CGColorSpaceRelease(cs);
    for (i = 0; i < H1_NENC; i++) {
        const char *nm, *tx;
        int lo, hi, v = h1_control(i, &lo, &hi, &nm, &tx);
        NSRect r = [self encRect:i];
        [[NSColor colorWithWhite:menc == i ? 0.3 : 0.2 alpha:1] set];
        [[NSBezierPath bezierPathWithRoundedRect:r xRadius:6 yRadius:6] fill];
        [self text:nm at:NSMakeRect(r.origin.x, r.origin.y + 5, 64, 14) size:9 color:NSColor.lightGrayColor];
        [self text:tx at:NSMakeRect(r.origin.x, r.origin.y + 21, 64, 16) size:11 color:NSColor.whiteColor];
        [[NSColor systemOrangeColor] set];
        if (hi > lo) NSRectFill(NSMakeRect(r.origin.x + 6, r.origin.y + 48, 52.0 * (v - lo) / (hi - lo), 4));
    }
    for (i = 0; i < H1_NBTN; i++) {
        NSRect r = [self btnRect:i];
        [(bl >> i & 1u ? NSColor.systemOrangeColor : [NSColor colorWithWhite:0.26 alpha:1]) set];
        [[NSBezierPath bezierPathWithRoundedRect:r xRadius:5 yRadius:5] fill];
        [self text:BTN[i] at:NSMakeRect(r.origin.x, r.origin.y + 7, 64, 16) size:11 color:NSColor.whiteColor];
    }
    [self text:"R (or the ARP button) held: CHORDS.  A S D F G H J play C to B.\nE next chord (hold: one a bar), W back. T Y U alter it.\nLower on a key is harder; Shift too.\nTab HOME   Space PLAY   Return REC   - = octave\nDrag a knob up or down, or scroll over it."
          at:NSMakeRect(SCR + 10, 400, PANEL - 20, 78) size:10 color:NSColor.lightGrayColor];
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < H1_NKEYS; i++) {
            NSRect r = NSInsetRect([self keyRect:i], 1.5, 1.5);
            if (black(i) != pass) continue;
            [[NSColor colorWithWhite:held[i] ? 0.6 : pass ? 0.05 : 0.9 alpha:1] set];
            NSRectFill(r);
            if ((lit | mid) >> i & 1u) {
                [[NSColor.systemOrangeColor colorWithAlphaComponent:lit >> i & 1u ? 1.0 : 0.4] set];
                NSRectFill(NSMakeRect(r.origin.x + 4, NSMaxY(r) - 16, r.size.width - 8, 10));
            }
        }
}
- (void)play:(int)k down:(int)d vel:(int)v
{
    if (held[k] == d) return;
    held[k] = (uint8_t)d;
    h1_key_vel(k, d, v);
}
- (void)letGo
{
    int i;
    for (i = 0; i < H1_NKEYS; i++) [self play:i down:0 vel:0];
    for (i = 0; i < H1_NBTN; i++) h1_button(i, 0);
    mkey = mbtn = menc = -1;
}
- (int)keyAt:(NSPoint)p
{
    int pass, i;
    for (pass = 1; pass >= 0; pass--)
        for (i = 0; i < H1_NKEYS; i++)
            if (black(i) == pass && NSPointInRect(p, [self keyRect:i])) return i;
    return -1;
}
- (int)encAt:(NSPoint)p { int i; for (i = 0; i < H1_NENC; i++) if (NSPointInRect(p, [self encRect:i])) return i; return -1; }
- (void)turn:(int)e by:(double)d
{
    int n;
    int lo = 0, hi = 0;
    h1_control(e, &lo, &hi, 0, 0);
    acc[e] += d / (hi - lo < 40 ? 14.0 : 3.0);           /* (a list turns slower than a number) */
    n = (int)acc[e];
    acc[e] -= n;
    if (n) h1_encoder(e, n);
}
- (void)mouseDown:(NSEvent *)e
{
    NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
    int i, k = [self keyAt:p];
    if (k >= 0) {
        NSRect r = [self keyRect:k];
        mkey = k;
        [self play:k down:1 vel:(int)(20 + 107 * (p.y - r.origin.y) / r.size.height)];
        return;
    }
    for (i = 0; i < H1_NBTN; i++)
        if (NSPointInRect(p, [self btnRect:i])) { mbtn = i; h1_button(i, 1); return; }
    menc = [self encAt:p];
}
- (void)mouseDragged:(NSEvent *)e
{
    if (menc >= 0) [self turn:menc by:-e.deltaY];
}
- (void)mouseUp:(NSEvent *)e
{
    (void)e;
    if (mkey >= 0) [self play:mkey down:0 vel:0];
    if (mbtn >= 0) h1_button(mbtn, 0);
    mkey = mbtn = menc = -1;
}
- (void)scrollWheel:(NSEvent *)e
{
    int i = [self encAt:[self convertPoint:e.locationInWindow fromView:nil]];
    if (i >= 0) [self turn:i by:e.hasPreciseScrollingDeltas ? e.scrollingDeltaY : e.scrollingDeltaY * 6];
}
- (void)press:(NSEvent *)e down:(int)d
{
    NSString *s = e.charactersIgnoringModifiers.lowercaseString;
    unichar c = s.length ? [s characterAtIndex:0] : 0;
    int i, b = -1;
    if (e.isARepeat) return;
    if (c == ':') c = ';';                       /* (with Shift) */
    if (c == '"') c = '\'';
    for (i = 0; i < NMAP; i++)
        if (MAP[i].c == c) { [self play:MAP[i].key down:d vel:e.modifierFlags & NSEventModifierFlagShift ? 127 : 85]; return; }
    if (c == 'r') b = H1_BTN_ARP;
    if (e.keyCode == 48) b = H1_BTN_HOME;
    if (c == ' ') b = H1_BTN_PLAY;
    if (c == '\r') b = H1_BTN_REC;
    if (c == '-') b = H1_BTN_OCTDN;
    if (c == '=') b = H1_BTN_OCTUP;
    if (b >= 0) h1_button(b, d);
}
- (void)keyDown:(NSEvent *)e { if (!(e.modifierFlags & NSEventModifierFlagCommand)) [self press:e down:1]; }
- (void)keyUp:(NSEvent *)e { [self press:e down:0]; }
@end

@interface App : NSObject <NSApplicationDelegate, NSWindowDelegate>
@end
@implementation App
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { (void)a; return YES; }
- (void)windowDidResignKey:(NSNotification *)n { [(Panel *)((NSWindow *)n.object).contentView letGo]; }
@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        AudioStreamBasicDescription f = {44100, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 4, 1, 4, 2, 16, 0};
        AudioQueueRef q;
        AudioQueueBufferRef b;
        NSApplication *app = [NSApplication sharedApplication];
        App *del = [[App alloc] init];
        NSRect r = NSMakeRect(0, 0, SCR + PANEL, SCR + KEYH);
        Panel *v = [[Panel alloc] initWithFrame:r];
        NSMenuItem *mi = [[NSMenuItem alloc] init];
        NSDate *t0 = [NSDate date];
        int i;
        h1_init(44100);
        h1_master(700);
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        app.delegate = del;
        app.mainMenu = [[NSMenu alloc] init];
        [app.mainMenu addItem:mi];
        mi.submenu = [[NSMenu alloc] init];
        [mi.submenu addItemWithTitle:@"Quit Doodle" action:@selector(terminate:) keyEquivalent:@"q"];
        NSWindow *w = [[NSWindow alloc] initWithContentRect:r styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                    backing:NSBackingStoreBuffered defer:NO];
        w.title = @"Doodle";
        w.contentView = v;
        w.delegate = del;
        w.releasedWhenClosed = NO;
        [w center];
        [w makeKeyAndOrderFront:nil];
        [w makeFirstResponder:v];
        [app activateIgnoringOtherApps:YES];
        if (AudioQueueNewOutput(&f, audio, NULL, NULL, NULL, 0, &q) == noErr) {
            for (i = 0; i < 3; i++)
                if (AudioQueueAllocateBuffer(q, 512 * 4, &b) == noErr) audio(NULL, q, b);
            if (AudioQueueStart(q, NULL) != noErr) fprintf(stderr, "Doodle: no sound (the audio output did not start)\n");
        } else
            fprintf(stderr, "Doodle: no sound (no audio output)\n");
        NSTimer *tm = [NSTimer timerWithTimeInterval:1.0 / 60.0 repeats:YES block:^(NSTimer *t) {
            (void)t;
            h1_frame((uint32_t)(-t0.timeIntervalSinceNow * 1000.0) + 1000u);
            h1_present(0);
            v.needsDisplay = YES;
            if (argc > 2 && -t0.timeIntervalSinceNow > 4.0) {        /* --shot FILE: a picture of the window, for checking it */
                NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
                [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
                [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(argv[2]) atomically:YES];
                exit(0);
            }
        }];
        [[NSRunLoop currentRunLoop] addTimer:tm forMode:NSRunLoopCommonModes];
        if (argc > 2) {
            h1_button(H1_BTN_ARP, 1);
            [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:NO block:^(NSTimer *t) { (void)t; h1_button(H1_BTN_ARP, 0); h1_key_vel(7, 1, 100); }];
        }
        [app run];
    }
    return 0;
}
