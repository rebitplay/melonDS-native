/*
 * The only header an app may include from this repository.
 *
 * Plain C, no operating-system or web types. One session per process: the console runtime behind it
 * is global. Every call on a session comes from one thread, between two frames; the app queues what
 * its other threads want. Nothing here allocates while frames run.
 */
#ifndef POCKET_CORE_H
#define POCKET_CORE_H

#include <stddef.h>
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
#define PK_API_VERSION 2u

#define PK_SCREEN_WIDTH 256
#define PK_SCREEN_HEIGHT 192
#define PK_AUDIO_RATE 48000
/* A DS makes 33513982 / 560190 frames a second, about 59.8261. */
#define PK_FRAME_NANOSECONDS 16715113
#define PK_GAME_ID_BYTES 32

typedef struct pk_session pk_session;

typedef enum pk_result
{
    PK_OK = 0,
    PK_E_ARGUMENT = 1,
    PK_E_ROM = 2,           /* not a DS game, or damaged */
    PK_E_MEMORY = 3,
    PK_E_NO_JIT = 4,        /* PK_CPU_JIT where generated code cannot run */
    PK_E_FAULT = 5,         /* the consoles may have lost step; the session has to end or read a checkpoint */
    PK_E_STOPPED = 6,       /* the game switched the console off */
    PK_E_SAVE_SIZE = 7,     /* not the size of this game's battery save */
    PK_E_STATE_DAMAGED = 8,
    PK_E_STATE_VERSION = 9, /* made by a core with another state ABI */
    PK_E_STATE_GAME = 10,   /* made by another game */
    PK_E_STATE_CPU = 11     /* made in the other CPU mode; the two are not exact copies of each other */
} pk_result;

typedef enum pk_cpu
{
    PK_CPU_INTERPRETER = 0,
    PK_CPU_JIT = 1,  /* refuses to load where it cannot run, so a measurement never uses the wrong one */
    PK_CPU_AUTO = 2  /* the JIT where it works, otherwise the interpreter */
} pk_cpu;

typedef struct pk_config
{
    uint32_t size;     /* sizeof(pk_config) */
    int32_t consoles;  /* 1 to 4 */
    int32_t cpu;       /* pk_cpu */
    int32_t clock[6];  /* year, month, day, hour, minute, second; the core never reads the real one */
    uint64_t seed;     /* the consoles' radio addresses */
} pk_config;

PK_API uint32_t pk_api_version(void);

/*
 * "<core build>|<source revision>|<engine build>|<engine ABI>", for example
 * "core-dev|a281d8158151|melonds-dual-parallel-1|rebit-melonds-parallel-v1".
 * Static storage; never NULL.
 */
PK_API const char *pk_identity(void);

/* 1 when this binary contains the ARM64/x86-64 JIT, 0 when it can only interpret (iOS). */
PK_API int pk_has_jit(void);

/* NULL when the JIT works on this device, otherwise why not. Static storage. */
PK_API const char *pk_jit_problem(void);

/* Names the format of states; a state of another one is refused. */
PK_API const char *pk_state_abi(void);

/* level: 1 information, 2 warning, 3 error. Called from any thread; the message has no file names. */
typedef void (*pk_log_callback)(int level, const char *message, void *user);
PK_API void pk_set_log(pk_log_callback callback, void *user);

/* NULL when a session exists already or the configuration is wrong. */
PK_API pk_session *pk_create(const pk_config *config);
PK_API void pk_destroy(pk_session *session);

/*
 * Starts every console with this game. The core keeps its own copy. game_id is the app's name for the
 * file, its SHA-256: states carry it.
 */
PK_API pk_result pk_load(pk_session *session, const uint8_t *rom, size_t size, const uint8_t game_id[PK_GAME_ID_BYTES]);

/* Off and on again. The battery save stays. */
PK_API void pk_reset(pk_session *session);

/* The CPU mode that really runs: PK_CPU_INTERPRETER or PK_CPU_JIT. */
PK_API pk_cpu pk_running_cpu(const pk_session *session);

PK_API void pk_set_clock(pk_session *session, const int32_t clock[6]);

/* What went wrong last, in English, for the log. Never NULL. */
PK_API const char *pk_error(const pk_session *session);

/*
 * Input of a seat for the next frames, 1 = pressed: bits 0 to 9 A B Select Start Right Left Up Down R L,
 * 10 X, 11 Y, 12 the pen is down, 13 to 20 its x, 21 to 28 its y on the lower screen.
 */
PK_API void pk_set_input(pk_session *session, int seat, uint32_t packed);

PK_API pk_result pk_run_frame(pk_session *session);

/* Whose picture and sound are made. Seat 0 after loading. */
PK_API void pk_set_view(pk_session *session, int seat);

/* The two screens, BGRA with 8 bits each, 256x192 without gaps. Valid until the next frame. */
PK_API int pk_screens(const pk_session *session, int seat, const uint32_t **top, const uint32_t **bottom);

/* Moves up to `frames` stereo S16 frames at 48 kHz into dst; returns how many. */
PK_API int pk_audio_read(pk_session *session, int16_t *dst, int frames);

/* The battery save, as raw .sav bytes. Size 0: the game has none. */
PK_API size_t pk_save_size(const pk_session *session, int seat);
/* Changes with every write of the game, so the app knows when to store. */
PK_API uint32_t pk_save_generation(const pk_session *session, int seat);
PK_API pk_result pk_save_copy(const pk_session *session, int seat, uint8_t *dst, size_t size);
/* Before the first frame, or followed by pk_reset. The size must be exact. */
PK_API pk_result pk_save_import(pk_session *session, int seat, const uint8_t *data, size_t size);

/*
 * A state of a session with one console, with a header that names its ABI, CPU mode and game, and a
 * checksum. Reading one that does not fit leaves the running game as it is.
 */
PK_API size_t pk_state_size(pk_session *session);
/* Returns the bytes written, 0 on failure. */
PK_API size_t pk_state_write(pk_session *session, uint8_t *dst, size_t capacity);
PK_API pk_result pk_state_read(pk_session *session, const uint8_t *data, size_t size);

/* Of the consoles' main memory and frame numbers: equal on devices that are in step. */
PK_API uint32_t pk_state_hash(const pk_session *session);
PK_API uint32_t pk_frame(const pk_session *session);
PK_API uint32_t pk_radio_received(const pk_session *session, int seat);

/* pocket-lockstep-1. One caller at a time, independent of the emulator lock.
 * A packet has the newest sample index, last hash index and hash, then eight
 * packed inputs newest first. The transport encodes each word big endian. */
#define PK_LINK_WORDS 11
#define PK_LINK_INTERVAL 300
typedef struct pk_link pk_link;
PK_API pk_link *pk_link_create(void);
PK_API void pk_link_destroy(pk_link *link);
PK_API int pk_link_needs_sample(const pk_link *link);
PK_API void pk_link_sample(pk_link *link, uint32_t input);
PK_API int pk_link_packet(const pk_link *link, uint32_t packet[PK_LINK_WORDS]);
PK_API void pk_link_receive(pk_link *link, const uint32_t packet[PK_LINK_WORDS]);
/* 1 ready, 0 waiting, -1 inconsistent input or divergent hash. */
PK_API int pk_link_inputs(const pk_link *link, uint32_t *local, uint32_t *remote);
PK_API uint32_t pk_link_frame(const pk_link *link);
/* After one successfully emulated frame. Hash every PK_LINK_INTERVAL frames. */
PK_API void pk_link_commit(pk_link *link, uint32_t hash);

#ifdef __cplusplus
}
#endif

#endif
