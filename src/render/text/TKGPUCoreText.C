#ifdef TKGPU_TEXT_CORETEXT
#include "TKGPUCoreText.H"
#include "../../core/TKGPUList.H"
#include "TKGPUUtf8.H"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void emit_mask(tg_canvas *c, tg_rect clip, int x, int y, int w, int h,
                      const unsigned char *data, size_t stride, uint32_t rgb) {
    tg_rect q;
    if(!tg_rect_intersect(clip, (tg_rect){x, y, w, h}, &q)) return;
    for(int row = q.y - y; row < q.y - y + q.h; row++) {
        const unsigned char *p = data + (size_t)row * stride;
        int col = q.x - x, end = col + q.w;
        while(col < end) {
            unsigned alpha = p[col];
            int first = col++;
            while(col < end && p[col] == alpha) col++;
            if(alpha) tg_canvas_fill_alpha(c, (tg_rect){x + first, y + row, col - first, 1}, rgb, alpha);
        }
    }
}

static size_t utf8_to_utf16_index(const char *utf8, size_t byte_off) {
    size_t off = 0, u16 = 0, total = strlen(utf8);
    if(byte_off > total) byte_off = total;
    while(off < byte_off) {
        uint32_t cp = 0; size_t used = 0;
        if(tg_utf8_decode((const unsigned char *)utf8 + off, total - off, &cp, &used) != TG_OK) break;
        off += used;
        u16 += (cp > 0xffffu) ? 2u : 1u;
    }
    return u16;
}

static size_t utf16_to_utf8_index(const char *utf8, size_t u16_target) {
    size_t off = 0, u16 = 0, total = strlen(utf8);
    while(off < total && u16 < u16_target) {
        uint32_t cp = 0; size_t used = 0;
        if(tg_utf8_decode((const unsigned char *)utf8 + off, total - off, &cp, &used) != TG_OK) break;
        size_t step = (cp > 0xffffu) ? 2u : 1u;
        if(u16 + step > u16_target) break;
        u16 += step;
        off += used;
    }
    return off;
}

int tg_coretext_native(const char *text, int scale, unsigned active_dpi,
                       int *width, int *height,
                       tg_canvas *c, tg_rect clip, int x, int y, uint32_t rgb,
                       size_t *byte, int *pixel, int hit, size_t selection_end,
                       const char *font_spec, tg_visual_cursor *cursor) {
    if(!text || !*text || scale < 1 || scale > 16) return TG_ERROR;
    double dpi = active_dpi ? (double)active_dpi : 96.0;
    double pixels = 12.0 * (double)scale * (dpi / 96.0);
    char family[128] = "Helvetica Neue";
    int bold = 0, italic = 0;
    if(font_spec && *font_spec) {
        const char *cur = font_spec; char name[128], val[32];
        if(tg_list_next(&cur, name, sizeof name) == 1 && tg_list_next(&cur, val, sizeof val) == 1) {
            char *end = NULL;
            double pts = strtod(val, &end);
            if(*val && !*end && pts != 0.0 && pts >= -256.0 && pts <= 256.0) {
                pixels = (pts < 0.0 ? -pts : pts * dpi / 72.0) * (double)scale;
                strncpy(family, name, sizeof family - 1);
                family[sizeof family - 1] = 0;
                while(tg_list_next(&cur, val, sizeof val) == 1) {
                    if(!strcmp(val, "bold")) bold = 1;
                    if(!strcmp(val, "italic")) italic = 1;
                }
            }
        }
    }

    CFStringRef cf_family = CFStringCreateWithCString(kCFAllocatorDefault, family, kCFStringEncodingUTF8);
    CTFontRef base_font = cf_family ? CTFontCreateWithName(cf_family, (CGFloat)pixels, NULL) : NULL;
    if(cf_family) CFRelease(cf_family);
    if(!base_font) base_font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, (CGFloat)pixels, NULL);
    if(!base_font) return TG_ERROR;

    CTFontRef font = base_font;
    if(bold || italic) {
        CTFontSymbolicTraits traits = (bold ? kCTFontBoldTrait : 0) | (italic ? kCTFontItalicTrait : 0);
        CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(base_font, (CGFloat)pixels, NULL, traits, traits);
        if(styled) { CFRelease(base_font); font = styled; }
    }

    CFStringRef cf_text = CFStringCreateWithCString(kCFAllocatorDefault, text, kCFStringEncodingUTF8);
    if(!cf_text) { CFRelease(font); return TG_ERROR; }

    const void *keys[] = { kCTFontAttributeName, kCTForegroundColorFromContextAttributeName };
    const void *vals[] = { font, kCFBooleanTrue };
    CFDictionaryRef attrs = CFDictionaryCreate(kCFAllocatorDefault, keys, vals, 2,
                                               &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef astr = attrs ? CFAttributedStringCreate(kCFAllocatorDefault, cf_text, attrs) : NULL;
    CTLineRef line = astr ? CTLineCreateWithAttributedString(astr) : NULL;
    if(astr) CFRelease(astr);
    if(attrs) CFRelease(attrs);
    CFRelease(cf_text);
    if(!line) { CFRelease(font); return TG_ERROR; }

    CGFloat ascent = 0, descent = 0, leading = 0;
    double adv = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
    int w = (int)ceil(adv); if(w < 1) w = 1;
    int h = (int)ceil(ascent + descent + leading); if(h < 1) h = 1;
    if(w > 16384 || h > 16384 || (size_t)w * (size_t)h > 4u * 1024u * 1024u) {
        CFRelease(line); CFRelease(font); return TG_ERROR;
    }

    if(c && byte && !pixel) {
        size_t u16_a = utf8_to_utf16_index(text, *byte);
        size_t u16_b = utf8_to_utf16_index(text, selection_end);
        int x1 = (int)floor(CTLineGetOffsetForStringIndex(line, (CFIndex)u16_a, NULL));
        int x2 = (int)ceil(CTLineGetOffsetForStringIndex(line, (CFIndex)u16_b, NULL));
        if(x2 < x1) { int t = x1; x1 = x2; x2 = t; }
        if(x2 > x1) tg_raster_fill(c, clip, (tg_rect){x + x1, y, x2 - x1, h}, rgb);
        *width = w; *height = h;
        CFRelease(line); CFRelease(font);
        return TG_OK;
    }

    if(byte && pixel) {
        if(hit == 1) {
            CFIndex idx = CTLineGetStringIndexForPosition(line, CGPointMake((CGFloat)*pixel, 0));
            if(idx < 0) idx = 0;
            *byte = utf16_to_utf8_index(text, (size_t)idx);
            if(cursor) *cursor = (tg_visual_cursor){*byte, (size_t)idx, 0, 0, 1};
        } else if(hit == 2 || hit == 3) {
            size_t cur_off = *byte, total = strlen(text);
            if(hit == 2 && cur_off > 0) {
                cur_off--;
                while(cur_off > 0 && ((unsigned char)text[cur_off] & 0xc0u) == 0x80u) cur_off--;
            } else if(hit == 3 && cur_off < total) {
                uint32_t cp = 0; size_t used = 0;
                if(tg_utf8_decode((const unsigned char *)text + cur_off, total - cur_off, &cp, &used) == TG_OK) cur_off += used;
            }
            *byte = cur_off;
            if(cursor) cursor->valid = 0;
        } else {
            size_t u16 = utf8_to_utf16_index(text, *byte);
            *pixel = (int)floor(CTLineGetOffsetForStringIndex(line, (CFIndex)u16, NULL) + 0.5);
        }
    }

    if(c) {
        unsigned char *buf = (unsigned char *)calloc((size_t)w * (size_t)h, 1u);
        if(!buf) { CFRelease(line); CFRelease(font); return TG_ERROR; }
        CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
        CGContextRef ctx = gray ? CGBitmapContextCreate(buf, (size_t)w, (size_t)h, 8, (size_t)w, gray, kCGImageAlphaNone) : NULL;
        if(gray) CGColorSpaceRelease(gray);
        if(!ctx) { free(buf); CFRelease(line); CFRelease(font); return TG_ERROR; }
        CGContextSetAllowsAntialiasing(ctx, true);
        CGContextSetShouldAntialias(ctx, true);
        CGContextSetGrayFillColor(ctx, 1.0, 1.0);
        CGContextSetTextPosition(ctx, 0.0, descent);
        CTLineDraw(line, ctx);
        CGContextFlush(ctx);
        CGContextRelease(ctx);
        emit_mask(c, clip, x, y, w, h, buf, (size_t)w, rgb);
        free(buf);
    }

    *width = w; *height = h;
    CFRelease(line);
    CFRelease(font);
    return TG_OK;
}
#else
typedef int tg_coretext_unused_unit;
#endif
