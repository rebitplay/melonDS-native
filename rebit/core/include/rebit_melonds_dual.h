#ifndef REBIT_MELONDS_DUAL_H
#define REBIT_MELONDS_DUAL_H

#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

enum
{
    REBIT_MELONDS_DUAL_API_VERSION = 1,
    REBIT_MELONDS_DUAL_WIDTH = 256,
    REBIT_MELONDS_DUAL_HEIGHT = 384,
    REBIT_MELONDS_DUAL_AUDIO_SAMPLE_RATE = 48000,
};

/* Startup profiles used by the NDS netplay layer.  The legacy md_load()
 * entrypoint remains the replicated-ROM Lockstep profile. */
enum
{
    REBIT_MELONDS_DUAL_BOOT_REPLICATED = 0,
    REBIT_MELONDS_DUAL_BOOT_DOWNLOAD_PLAY_HOST = 1,
    REBIT_MELONDS_DUAL_BOOT_DOWNLOAD_PLAY_CLIENT = 2,
};

uint32_t md_api_version(void);
const char* md_runtime_abi(void);
const char* md_build_id(void);
const char* md_last_error(void);

int md_load(const uint8_t* rom, uint32_t rom_length, int players, uint32_t seed_low, uint32_t seed_high);
int md_load_with_profile(
    const uint8_t* rom,
    uint32_t rom_length,
    int players,
    uint32_t seed_low,
    uint32_t seed_high,
    int boot_profile,
    const uint8_t* bios7,
    uint32_t bios7_length,
    const uint8_t* bios9,
    uint32_t bios9_length,
    const uint8_t* firmware,
    uint32_t firmware_length);
/* Per-seat cartridges for replicated Local Wireless.  md_stage_rom() returns a
 * core-owned buffer of `length` bytes for the caller to fill; md_load_staged()
 * boots every seat from its own buffer (seats left unstaged run seat 0's ROM)
 * and always releases the staged buffers. */
uint8_t* md_stage_rom(int player, uint32_t length);
int md_load_staged(int players, uint32_t seed_low, uint32_t seed_high);
/* A guest seat with no cartridge boots the DS menu for DS Download Play; it needs the real
 * BIOS and firmware, staged with md_stage_system_file (kind 7, 9 or 0 for the firmware). */
int md_stage_download_play(int player);
uint8_t* md_stage_system_file(int kind, uint32_t length);
/* The DS nickname (UTF-16 code units, up to 10) a seat's console shows, staged before md_load_staged. */
int md_stage_nickname(int player, const uint16_t* units, uint32_t count);
/* For the next load. The JIT is only used where it works: md_cpu_jit() says what runs,
 * md_jit_problem() why it cannot (NULL when it can). */
void md_set_cpu_mode(int jit);
int md_cpu_jit(void);
const char* md_jit_problem(void);
/* The consoles' clock, for the next load and for what already runs. */
void md_set_clock(int year, int month, int day, int hour, int minute, int second);
void md_reset(void);
/* The game switched its console off, or crashed it. */
int md_stopped(int player);
/* level: 1 info, 2 warning, 3 error. Called from any thread. */
typedef void (*md_log_callback)(int level, const char* message, void* user);
void md_set_log(md_log_callback callback, void* user);
int md_boot_profile(void);
void md_destroy(void);
int md_is_loaded(void);
int md_player_count(void);

void md_set_visible_player(int player);
int md_visible_player(void);
void md_set_frame_skip(int skip);
int md_frame_drawn(void);
#ifdef REBIT_MELONDS_ROLLBACK_PLAYGROUND
/* Local diagnostics only; invalidates the rollback ring when changed. */
int md_set_render_all(int enabled);
#endif
int md_set_input(int player, uint32_t keys, int touching, int touch_x, int touch_y);
int md_run_frame(void);
uint32_t md_frame(int player);

const uint32_t* md_framebuffer(int player);
/* The two pictures as the renderer keeps them (BGRA, 256x192), valid until the next frame. */
int md_screens(int player, const uint32_t** top, const uint32_t** bottom);
int md_width(void);
int md_height(void);

int md_audio_sample_rate(void);
int md_audio_available(void);
int md_audio_read(int maximum_frames);
const int16_t* md_audio_buffer(void);
#ifdef REBIT_MELONDS_DETERMINISTIC
/* Latest completed frame only; consumed from a presentation copy, not SPU state.
 * Consume after each md_run_frame. Restore clears these copies; replay regenerates
 * them. Selecting a visible seat does not invalidate deterministic snapshots. */
int md_audio_read_player(int player, int maximum_frames);
#endif

/* Straight into the caller's buffer, S16 stereo; returns the frames written. */
int md_audio_read_into(int16_t* output, int maximum_frames);

uint32_t md_save_size(int player);
/* Goes up with every change of the battery save. */
uint32_t md_save_generation(int player);
const uint8_t* md_save_data(int player);
int md_import_save(int player, const uint8_t* data, uint32_t length);

/* One console alone. With no output, export returns the size it needs. */
uint32_t md_export_console(int player, uint8_t* output, uint32_t capacity);
int md_import_console(int player, const uint8_t* data, uint32_t length);

int md_export_checkpoint(void);
uint32_t md_checkpoint_size(void);
const uint8_t* md_checkpoint_data(void);
void md_clear_checkpoint(void);
int md_import_checkpoint(uint8_t* data, uint32_t length);

void md_set_scheduler_jitter(uint32_t profile);
int md_inject_desync_for_test(int player, uint32_t offset, uint32_t value);
uint32_t md_state_hash(void);

uint32_t md_mp_packets_sent(int player);
uint32_t md_mp_packets_received(int player);
uint32_t md_mp_commands(int player);
uint32_t md_mp_replies(int player);
uint32_t md_mp_network_waits(void);
uint32_t md_mp_network_wait_reason(void);
/* Download Play radio bridge. Records are XMP1-framed and may contain one or
 * more LocalMP operations. The pointer remains valid until the next core call
 * that advances or clears the outgoing queue. */
uint32_t md_mp_outgoing_size(void);
const uint8_t* md_mp_outgoing_data(void);
void md_mp_outgoing_clear(void);
void md_mp_set_external_connected(int connected);
int md_mp_inject(const uint8_t* data, uint32_t length);
double md_last_frame_ms(void);

#ifdef REBIT_MELONDS_ROLLBACK
/* Experimental, process-local state ring. These are not network import APIs.
 * Returns total serialized bytes per slot, or zero on failure.
 * A slot must be loaded with the exact frame tag returned by md_frame(). */
uint32_t md_rollback_configure(uint32_t capacity);
int md_rollback_save_slot(uint32_t slot, uint32_t frame);
int md_rollback_load_slot(uint32_t slot, uint32_t frame);
uint32_t md_rollback_part_size(uint32_t slot, uint32_t part);
const uint8_t* md_rollback_part_data(uint32_t slot, uint32_t part);
#endif

#if defined(__cplusplus)
}
#endif

#endif
