#include "TKGPUDisplayScale.H"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
static DWORD g_dpi_tls_index = TLS_OUT_OF_INDEXES;
static volatile LONG g_dpi_tls_state = 0;

static DWORD dpi_tls_slot(void) {
    if(InterlockedCompareExchange(&g_dpi_tls_state, 1, 0) == 0) {
        g_dpi_tls_index = TlsAlloc();
        InterlockedExchange(&g_dpi_tls_state, 2);
    } else {
        while(InterlockedCompareExchange(&g_dpi_tls_state, 2, 2) != 2) Sleep(0);
    }
    return g_dpi_tls_index;
}

unsigned tg_text_get_active_dpi(void) {
    DWORD slot = dpi_tls_slot();
    if(slot == TLS_OUT_OF_INDEXES) return TG_DPI_DEFAULT;
    uintptr_t stored = (uintptr_t)TlsGetValue(slot);
    return stored ? tg_dpi_clamp((unsigned)stored) : TG_DPI_DEFAULT;
}

void tg_text_set_active_dpi(unsigned dpi) {
    DWORD slot = dpi_tls_slot();
    if(slot == TLS_OUT_OF_INDEXES) return;
    unsigned clamped = tg_dpi_clamp(dpi);
    (void)TlsSetValue(slot, (LPVOID)(uintptr_t)clamped);
}
#else
#include <pthread.h>
static pthread_key_t g_dpi_tls_key;
static pthread_once_t g_dpi_tls_once = PTHREAD_ONCE_INIT;
static int g_dpi_tls_ready = 0;

static void dpi_tls_init(void) {
    g_dpi_tls_ready = (pthread_key_create(&g_dpi_tls_key, NULL) == 0);
}

unsigned tg_text_get_active_dpi(void) {
    pthread_once(&g_dpi_tls_once, dpi_tls_init);
    if(!g_dpi_tls_ready) return TG_DPI_DEFAULT;
    uintptr_t stored = (uintptr_t)pthread_getspecific(g_dpi_tls_key);
    return stored ? tg_dpi_clamp((unsigned)stored) : TG_DPI_DEFAULT;
}

void tg_text_set_active_dpi(unsigned dpi) {
    pthread_once(&g_dpi_tls_once, dpi_tls_init);
    if(!g_dpi_tls_ready) return;
    unsigned clamped = tg_dpi_clamp(dpi);
    (void)pthread_setspecific(g_dpi_tls_key, (void *)(uintptr_t)clamped);
}
#endif

unsigned tg_dpi_clamp(unsigned dpi) {
    if(!dpi) return TG_DPI_DEFAULT;
    if(dpi < TG_DPI_MIN) return TG_DPI_MIN;
    if(dpi > TG_DPI_MAX) return TG_DPI_MAX;
    return dpi;
}

double tg_dpi_to_scale(unsigned dpi) {
    return (double)tg_dpi_clamp(dpi) / (double)TG_DPI_DEFAULT;
}

double tg_dpi_to_tk_scaling(unsigned dpi) {
    return (double)tg_dpi_clamp(dpi) / 72.0;
}

unsigned tg_tk_scaling_to_dpi(double scaling) {
    if(!(scaling > 0.0) || !isfinite(scaling)) return TG_DPI_DEFAULT;
    double raw = scaling * 72.0;
    if(raw < (double)TG_DPI_MIN) return TG_DPI_MIN;
    if(raw > (double)TG_DPI_MAX) return TG_DPI_MAX;
    return tg_dpi_clamp((unsigned)(raw + 0.5));
}

int tg_dpi_scale_px(int px, unsigned dpi) {
    unsigned d = tg_dpi_clamp(dpi);
    if(d == TG_DPI_DEFAULT || px == 0) return px;
    int sign = px < 0 ? -1 : 1;
    int64_t mag = px < 0 ? -(int64_t)px : (int64_t)px;
    int64_t scaled = (mag * (int64_t)d + (TG_DPI_DEFAULT / 2)) / TG_DPI_DEFAULT;
    if(scaled < 1) scaled = 1;
    if(scaled > INT_MAX) scaled = INT_MAX;
    return (int)(sign * scaled);
}

int tg_dpi_unscale_px(int px, unsigned dpi) {
    unsigned d = tg_dpi_clamp(dpi);
    if(d == TG_DPI_DEFAULT || px == 0) return px;
    int sign = px < 0 ? -1 : 1;
    int64_t mag = px < 0 ? -(int64_t)px : (int64_t)px;
    int64_t unscaled = (mag * (int64_t)TG_DPI_DEFAULT + (int64_t)(d / 2)) / (int64_t)d;
    if(unscaled < 1) unscaled = 1;
    if(unscaled > INT_MAX) unscaled = INT_MAX;
    return (int)(sign * unscaled);
}

int tg_dpi_screen_mm(int pixels, unsigned dpi) {
    if(pixels <= 0) return 0;
    unsigned d = tg_dpi_clamp(dpi);
    double mm = ((double)pixels * 25.4) / (double)d;
    int rounded = (int)(mm + 0.5);
    return rounded > 0 ? rounded : 1;
}

int tg_dpi_parse_distance(const char *spec, unsigned dpi, double *out_pixels) {
    if(!spec || !*spec || !out_pixels) return 0;
    char *end = NULL;
    errno = 0;
    double value = strtod(spec, &end);
    if(errno || end == spec || !isfinite(value)) return 0;
    unsigned d = tg_dpi_clamp(dpi);
    double factor = 1.0;
    if(*end) {
        if(end[1] != '\0') return 0;
        switch(end[0]) {
        case 'p': factor = (double)d / 72.0; break;
        case 'i': factor = (double)d; break;
        case 'c': factor = (double)d / 2.54; break;
        case 'm': factor = (double)d / 25.4; break;
        default: return 0;
        }
    }
    *out_pixels = value * factor;
    return 1;
}
