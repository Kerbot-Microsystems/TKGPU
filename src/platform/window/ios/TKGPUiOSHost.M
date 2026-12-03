#import "TKGPUiOSHost.H"
#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/QuartzCore.h>
#include "../../../compat/tk/TKGPUWindow.H"
#include "../../time/TKGPUClock.H"
#include "TKGPUUtf8.H"
#include <stdlib.h>
#include <string.h>

@interface TKGPUiOSView : UIView <UIKeyInput>
@property (nonatomic, assign) tg_window *tgWindow;
@property (nonatomic, assign) CGImageRef frameImage;
- (void)presentCanvas:(tg_canvas *)canvas;
@end

@implementation TKGPUiOSView

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if(self) {
        self.multipleTouchEnabled = YES;
        self.opaque = YES;
        self.backgroundColor = [UIColor blackColor];
        self.contentScaleFactor = [UIScreen mainScreen].scale;
        UIPanGestureRecognizer *twoFingerPan = [[UIPanGestureRecognizer alloc]
            initWithTarget:self action:@selector(handleTwoFingerPan:)];
        twoFingerPan.minimumNumberOfTouches = 2;
        twoFingerPan.maximumNumberOfTouches = 2;
        [self addGestureRecognizer:twoFingerPan];
    }
    return self;
}

- (void)dealloc {
    if(_frameImage) { CGImageRelease(_frameImage); _frameImage = NULL; }
    [super dealloc];
}

- (BOOL)canBecomeFirstResponder { return YES; }
- (BOOL)hasText { return YES; }

- (void)insertText:(NSString *)text {
    if(!self.tgWindow || !text) return;
    const char *utf8 = [text UTF8String];
    if(!utf8) return;
    size_t len = strlen(utf8), off = 0;
    while(off < len) {
        uint32_t scalar = 0; size_t used = 0;
        if(tg_utf8_decode((const unsigned char *)utf8 + off, len - off, &scalar, &used) != TG_OK) break;
        if(scalar == '\n' || scalar == '\r') {
            tg_window_input(self.tgWindow, TG_KEY_DOWN, 0, 0, TG_KEY_RETURN);
            tg_window_input(self.tgWindow, TG_KEY_UP, 0, 0, TG_KEY_RETURN);
        } else if(scalar >= 32u && scalar != 127u && scalar <= 0x10ffffu) {
            tg_window_input(self.tgWindow, TG_TEXT_INPUT, 0, 0, scalar);
        }
        off += used;
    }
}

- (void)deleteBackward {
    if(!self.tgWindow) return;
    tg_window_input(self.tgWindow, TG_KEY_DOWN, 0, 0, TG_KEY_BACKSPACE);
    tg_window_input(self.tgWindow, TG_KEY_UP, 0, 0, TG_KEY_BACKSPACE);
}

- (void)handleTwoFingerPan:(UIPanGestureRecognizer *)gr {
    if(!self.tgWindow) return;
    CGFloat scale = self.contentScaleFactor > 0.0 ? self.contentScaleFactor : 1.0;
    CGPoint loc = [gr locationInView:self];
    CGPoint tr = [gr translationInView:self];
    [gr setTranslation:CGPointZero inView:self];
    int delta = (int)(tr.y * scale * 2.0);
    if(delta != 0) {
        tg_window_input(self.tgWindow, TG_WHEEL, (int)(loc.x * scale), (int)(loc.y * scale),
                        (uint32_t)(uint16_t)(int16_t)delta);
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if(!self.tgWindow) return;
    UITouch *t = [touches anyObject];
    if(!t) return;
    CGFloat scale = self.contentScaleFactor > 0.0 ? self.contentScaleFactor : 1.0;
    CGPoint pt = [t locationInView:self];
    int px = (int)(pt.x * scale), py = (int)(pt.y * scale);
    tg_window_input(self.tgWindow, TG_POINTER_MOVE, px, py, 0);
    tg_window_input(self.tgWindow, TG_POINTER_DOWN, px, py, 1u);
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if(!self.tgWindow) return;
    UITouch *t = [touches anyObject];
    if(!t) return;
    CGFloat scale = self.contentScaleFactor > 0.0 ? self.contentScaleFactor : 1.0;
    CGPoint pt = [t locationInView:self];
    tg_window_input(self.tgWindow, TG_POINTER_MOVE, (int)(pt.x * scale), (int)(pt.y * scale), 1u);
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    if(!self.tgWindow) return;
    UITouch *t = [touches anyObject];
    if(!t) return;
    CGFloat scale = self.contentScaleFactor > 0.0 ? self.contentScaleFactor : 1.0;
    CGPoint pt = [t locationInView:self];
    tg_window_input(self.tgWindow, TG_POINTER_UP, (int)(pt.x * scale), (int)(pt.y * scale), 1u);
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self touchesEnded:touches withEvent:event];
}

- (void)presentCanvas:(tg_canvas *)canvas {
    if(!canvas) return;
    int w = tg_canvas_width(canvas), h = tg_canvas_height(canvas);
    if(w <= 0 || h <= 0) return;
    const uint32_t *pixels = tg_canvas_pixels(canvas);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGDataProviderRef prov = CGDataProviderCreateWithData(NULL, pixels, (size_t)w * (size_t)h * 4u, NULL);
    CGImageRef img = CGImageCreate((size_t)w, (size_t)h, 8, 32, (size_t)w * 4u, cs,
                                   kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst,
                                   prov, NULL, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(prov);
    CGColorSpaceRelease(cs);
    if(img) {
        if(_frameImage) CGImageRelease(_frameImage);
        _frameImage = img;
        self.layer.contents = (__bridge id)img;
        [self setNeedsDisplay];
    }
}

@end

typedef struct {
    tg_window *owner;
    TKGPUiOSView *view;
    int pixel_w;
    int pixel_h;
    unsigned dpi;
    int visible;
} tg_ios_window;

static tg_ios_window *g_active_ios = NULL;

void *TKGPU_iOSGetRootView(void) {
    return (g_active_ios && g_active_ios->view) ? (__bridge void *)g_active_ios->view : NULL;
}

void TKGPU_iOSAttachView(void *uiview_ptr) {
    if(!g_active_ios || !uiview_ptr) return;
    UIView *parent = (__bridge UIView *)uiview_ptr;
    if(g_active_ios->view && g_active_ios->view.superview != parent) {
        g_active_ios->view.frame = parent.bounds;
        g_active_ios->view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [parent addSubview:g_active_ios->view];
    }
}

int tg_ios_clipboard_put(const char *utf8) {
    if(!utf8) return 0;
    @autoreleasepool {
        NSString *str = [NSString stringWithUTF8String:utf8];
        if(!str) return 0;
        [UIPasteboard generalPasteboard].string = str;
        return 1;
    }
}

int tg_ios_clipboard_get(char *out, size_t cap) {
    if(!out || !cap) return 0;
    @autoreleasepool {
        NSString *str = [UIPasteboard generalPasteboard].string;
        if(!str) return 0;
        const char *utf8 = [str UTF8String];
        if(!utf8) return 0;
        size_t len = strlen(utf8);
        if(len >= cap) len = cap - 1u;
        memcpy(out, utf8, len);
        out[len] = 0;
        return 1;
    }
}

int tg_window_open(tg_window *w) {
    if(!w) return 0;
    @autoreleasepool {
        tg_ios_window *n = (tg_ios_window *)calloc(1, sizeof *n);
        if(!n) return 0;
        UIScreen *scr = [UIScreen mainScreen];
        CGFloat scale = scr ? scr.scale : 2.0;
        CGRect bounds = scr ? scr.bounds : CGRectMake(0, 0, 390, 844);
        n->owner = w;
        n->dpi = (unsigned)(96.0 * scale + 0.5);
        n->pixel_w = w->requested_width > 0 ? w->requested_width : (int)(bounds.size.width * scale);
        n->pixel_h = w->requested_height > 0 ? w->requested_height : (int)(bounds.size.height * scale);
        n->visible = 1;
        n->view = [[TKGPUiOSView alloc] initWithFrame:bounds];
        n->view.tgWindow = w;
        w->native = n;
        g_active_ios = n;
        tg_window_apply_dpi(w, n->dpi);
        w->dirty = 1;
        w->layout_dirty = 1;
        return 1;
    }
}

void tg_window_close_native(tg_window *w) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(n) {
        if(n->view) {
            n->view.tgWindow = NULL;
            [n->view removeFromSuperview];
            [n->view release];
            n->view = NULL;
        }
        if(g_active_ios == n) g_active_ios = NULL;
    }
    if(w) w->alive = 0;
}

void tg_window_free_native(tg_window *w) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(!n) return;
    tg_window_close_native(w);
    free(n);
    w->native = NULL;
}

int tg_window_poll_native(tg_window *w) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(!n || w->withdrawn || !n->visible) return 0;
    @autoreleasepool {
        if(n->view && n->view.superview) {
            CGFloat scale = n->view.contentScaleFactor > 0.0 ? n->view.contentScaleFactor : 1.0;
            int pw = (int)(n->view.bounds.size.width * scale + 0.5);
            int ph = (int)(n->view.bounds.size.height * scale + 0.5);
            if(pw > 0 && ph > 0 && (pw != n->pixel_w || ph != n->pixel_h)) {
                n->pixel_w = pw; n->pixel_h = ph;
                w->dirty = 1; w->layout_dirty = 1;
            }
        }
        if(w->dirty || w->layout_dirty) {
            uint64_t begin = 0, end = 0;
            (void)tg_clock_now(&begin);
            (void)tg_window_select(w, n->pixel_w, n->pixel_h);
            int changed = tg_window_refresh(w, n->pixel_w, n->pixel_h);
            if(changed && w->canvas) {
                [n->view presentCanvas:w->canvas];
                (void)tg_clock_now(&end);
                w->present_frames++;
                w->last_frame_us = end >= begin ? (end - begin) * 1000u : 0u;
                w->present_time_us += w->last_frame_us;
                return 1;
            }
        }
    }
    return 0;
}

int tg_window_set_title(tg_window *w, const char *title) { (void)w; (void)title; return 1; }
int tg_window_set_size(tg_window *w, int width, int height) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(!n || width <= 0 || height <= 0) return 0;
    n->pixel_w = width; n->pixel_h = height;
    w->dirty = 1; w->layout_dirty = 1;
    return 1;
}
int tg_window_set_geometry(tg_window *w, int width, int height, int pos, int x, int y, int nx, int ny) {
    (void)pos; (void)x; (void)y; (void)nx; (void)ny;
    return tg_window_set_size(w, width, height);
}
int tg_window_limits(tg_window *w) { (void)w; return 1; }
int tg_window_screen(tg_window *w, int *width, int *height) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(!width || !height) return 0;
    *width = n ? n->pixel_w : 1170;
    *height = n ? n->pixel_h : 2532;
    return 1;
}
int tg_window_origin(tg_window *w, int *x, int *y) { (void)w; if(x) *x = 0; if(y) *y = 0; return 1; }
int tg_window_set_visible(tg_window *w, int visible) {
    tg_ios_window *n = w ? (tg_ios_window *)w->native : NULL;
    if(n) { n->visible = visible ? 1 : 0; if(n->view) n->view.hidden = !visible; }
    return 1;
}
int tg_window_override(tg_window *w, int enabled) { if(w) w->override_redirect = enabled ? 1 : 0; return 1; }
int tg_window_custom_caption(tg_window *w, int enabled) { (void)w; (void)enabled; return 0; }
int tg_window_caption_action(tg_window *w, int action) { (void)w; (void)action; return 0; }
int tg_window_caption_state(tg_window *w) { (void)w; return 0; }
const char *tg_window_backend_name(const tg_window *w) { (void)w; return "ios-uikit"; }
const char *tg_window_dpi_awareness_name(void) { return "ios-retina-scale"; }
#else
typedef int tg_ios_host_non_ios_unused;
#endif
