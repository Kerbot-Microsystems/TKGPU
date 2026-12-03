#ifndef TKGPU_IOS_HOST_H
#define TKGPU_IOS_HOST_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* iOS UIKit integration helpers & clipboard bridge. */
void *TKGPU_iOSGetRootView(void);
void TKGPU_iOSAttachView(void *uiview_ptr);
int tg_ios_clipboard_put(const char *utf8);
int tg_ios_clipboard_get(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif
