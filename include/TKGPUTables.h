#ifndef TKGPU_TABLES_H
#define TKGPU_TABLES_H
#include "TKGPUHost.H"
#include "TKGPURetro.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t major,minor,bytes,available; } TKGPUTableInfo;
typedef struct { TKGPUTableInfo info; TKGPUHost *(*create)(void); int (*close)(TKGPUHost *); const char *(*result)(const TKGPUHost *); int (*call)(TKGPUHost *,size_t,const char *const *); int (*isOwner)(const TKGPUHost *); int (*eval)(TKGPUHost *,const char *); } TKGPUHostStubs;
typedef struct { TKGPUTableInfo info; unsigned (*major)(void); unsigned (*revision)(void); const char *(*version)(void); } TKGPUCompatStubs;
typedef struct { TKGPUTableInfo info; int (*theme)(TKGPUHost *,const char *); } TTKGPUStubs;
typedef struct { TKGPUTableInfo info; int (*read)(TKGPUHost *,const char *,int,int,void *,size_t); } TKGPURenderStubs;
typedef struct { TKGPUTableInfo info; int (*clear)(TKGPUHost *,const char *); int (*rect1bpp)(TKGPUStream *,int,int,int,int,int); } TKGPUCanvasStubs;
typedef struct { TKGPUTableInfo info; int (*windows)(void); int (*event)(int); } TKGPUPlatformStubs;
typedef struct { TKGPUTableInfo info; double (*lerp)(double,double,double); double (*smoothstep)(double); } TKGPUAnimationStubs;
typedef struct { TKGPUTableInfo info; unsigned (*columns)(unsigned,unsigned,unsigned); unsigned (*breakpoint)(unsigned,const unsigned *,unsigned); } TKGPUAdaptiveStubs;
typedef struct { TKGPUTableInfo info; int (*measure)(TKGPUHost *,const char *,const char *); } TKGPUFontStubs;
typedef struct { TKGPUTableInfo info; int (*focus)(TKGPUHost *,const char *); } TKGPUAccessibilityStubs;
typedef struct { TKGPUTableInfo info; int (*write)(TKGPUHost *,const char *,int,int,const void *,size_t); int (*bgra)(TKGPUHost *,const char *,int,int,const void *,size_t); int (*nv12)(TKGPUHost *,const char *,int,int,const void *,size_t,const void *,size_t); } TKGPUMediaStubs;
typedef struct { TKGPUTableInfo info; int (*navigate)(TKGPUHost *,const char *); } TKGPUWebStubs;
typedef struct { TKGPUTableInfo info; double (*cpuSeconds)(void); } TKGPUProfilerStubs;
TKGPU_HOST_API const void *TKGPU_QueryTable(const char *,uint32_t major,uint32_t minMinor,size_t minBytes);
#ifdef __cplusplus
}
#endif
#endif
