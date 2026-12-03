#ifndef TKGPU_ANDROID_HOST_H
#define TKGPU_ANDROID_HOST_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Cross-language C/JNI bridge for Android SurfaceView / NativeActivity integration. */
int TKGPU_AndroidAttachSurface(void *anative_window, int width, int height, unsigned dpi);
void TKGPU_AndroidDetachSurface(void);
void TKGPU_AndroidResize(int width, int height, unsigned dpi);
void TKGPU_AndroidTouch(int action, int x, int y, int pointer_id);
void TKGPU_AndroidScroll(int x, int y, int delta);
void TKGPU_AndroidKey(int android_keycode, int down);
void TKGPU_AndroidText(const char *utf8);
int TKGPU_AndroidClipboardPut(const char *utf8);
int TKGPU_AndroidClipboardGet(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif
