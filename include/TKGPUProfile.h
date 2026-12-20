#ifndef TKGPU_PROFILE_H
#define TKGPU_PROFILE_H
#if defined(__I86__) || defined(_M_I86)
# if !defined(__DOS__) && !defined(__WINDOWS__) && !defined(_WINDOWS)
#  error Expected Win16 or DOS
# endif
# define TKGPU_PROFILE_BITS 16
#elif defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__) || defined(_M_ARM64) || (defined(__riscv) && __riscv_xlen == 64)
# define TKGPU_PROFILE_BITS 64
#elif defined(__i386__) || defined(_M_IX86) || defined(__arm__) || defined(_M_ARM) || (defined(__riscv) && __riscv_xlen == 32)
# define TKGPU_PROFILE_BITS 32
#else
# error Unsupported TKGPU target
#endif
#if TKGPU_PROFILE_BITS != 16
typedef char TKGPUCheckWidth[sizeof(void*)*8==TKGPU_PROFILE_BITS?1:-1];
#endif
#endif
