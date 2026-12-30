/*
 * The only header an app may include from this repository.
 *
 * Plain C, no operating-system or web types. M0 has the identity calls only; loading, running,
 * video, audio, saves and sessions come in M1 (see rebit/PATCHES.md).
 */
#ifndef POCKET_CORE_H
#define POCKET_CORE_H

#include <stdint.h>

#if defined(__GNUC__)
#define PK_API __attribute__((visibility("default")))
#else
#define PK_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Bumped on any incompatible change to this header. */
#define PK_API_VERSION 1u

PK_API uint32_t pk_api_version(void);

/*
 * "<core build>|<source revision>|<engine build>|<engine ABI>", for example
 * "core-dev|a281d8158151|melonds-dual-parallel-1|rebit-melonds-parallel-v1".
 * Static storage; never NULL.
 */
PK_API const char *pk_identity(void);

/* 1 when this binary contains the ARM64/x86-64 JIT, 0 when it can only interpret (iOS). */
PK_API int pk_has_jit(void);

#ifdef __cplusplus
}
#endif

#endif
