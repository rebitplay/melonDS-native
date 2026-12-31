#include "pocket_core.h"

#include "rebit_melonds_dual.h"
#include "xxhash/xxhash.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>

#ifndef POCKET_CORE_BUILD
#define POCKET_CORE_BUILD "core-dev"
#endif
#ifndef POCKET_CORE_REVISION
#define POCKET_CORE_REVISION "unknown"
#endif

struct pk_session
{
    pk_config config {};
    std::uint8_t game[PK_GAME_ID_BYTES] {};
    std::size_t stateBytes = 0;
    std::string error;
};

namespace
{

constexpr char StateAbi[] = "pocket-state-1";
constexpr std::uint32_t PenDown = 1U << 12;
constexpr std::size_t MaximumRomBytes = 512U * 1024U * 1024U;
constexpr std::size_t MaximumStateBytes = 64U * 1024U * 1024U;

// Little endian, as every device this runs on.
struct StateHeader
{
    char magic[4];
    std::uint32_t headerBytes;
    char abi[24];
    char build[64]; // for the log and for a person; the ABI decides
    std::uint32_t cpu;
    std::uint32_t payloadBytes;
    std::uint8_t game[PK_GAME_ID_BYTES];
    std::uint64_t payloadHash;
    std::uint64_t headerHash; // of everything before it
};
static_assert(sizeof(StateHeader) == 152);
constexpr char StateMagic[4] = {'P', 'K', 'S', 'T'};

std::unique_ptr<pk_session> Session;

bool Loaded(const pk_session* session)
{
    return session && session == Session.get() && md_is_loaded();
}

pk_result Fail(pk_session* session, pk_result result, const char* message)
{
    session->error = message;
    return result;
}

std::uint64_t HeaderHash(const StateHeader& header)
{
    return XXH3_64bits(&header, offsetof(StateHeader, headerHash));
}

}

uint32_t pk_api_version(void)
{
    return PK_API_VERSION;
}

const char *pk_identity(void)
{
    static const std::string identity =
        std::string(POCKET_CORE_BUILD "|" POCKET_CORE_REVISION "|") + md_build_id() + "|" + md_runtime_abi();
    return identity.c_str();
}

int pk_has_jit(void)
{
#ifdef REBIT_MELONDS_DUAL_NATIVE_JIT
    return 1;
#else
    return 0;
#endif
}

const char *pk_jit_problem(void)
{
    return md_jit_problem();
}

const char *pk_state_abi(void)
{
    return StateAbi;
}

void pk_set_log(pk_log_callback callback, void *user)
{
    md_set_log(callback, user);
}

pk_session *pk_create(const pk_config *config)
{
    if (Session || !config || config->size != sizeof(pk_config) || config->consoles < 1 || config->consoles > 4
        || config->cpu < PK_CPU_INTERPRETER || config->cpu > PK_CPU_AUTO)
        return nullptr;
    Session.reset(new (std::nothrow) pk_session);
    if (Session)
        Session->config = *config;
    return Session.get();
}

void pk_destroy(pk_session *session)
{
    if (!session || session != Session.get())
        return;
    md_destroy();
    Session.reset();
}

pk_result pk_load(pk_session *session, const uint8_t *rom, size_t size, const uint8_t game_id[PK_GAME_ID_BYTES])
{
    if (!session || session != Session.get() || !rom || !game_id)
        return PK_E_ARGUMENT;
    if (size < 4096 || size > MaximumRomBytes)
        return Fail(session, PK_E_ROM, "The file is not the size of a DS game.");
    if (session->config.cpu == PK_CPU_JIT && pk_jit_problem())
        return Fail(session, PK_E_NO_JIT, pk_jit_problem());
    std::memcpy(session->game, game_id, PK_GAME_ID_BYTES);
    session->stateBytes = 0;
    const auto& clock = session->config.clock;
    md_set_clock(clock[0], clock[1], clock[2], clock[3], clock[4], clock[5]);
    md_set_cpu_mode(session->config.cpu != PK_CPU_INTERPRETER);
    const auto seed = session->config.seed;
    if (!md_load(rom, static_cast<std::uint32_t>(size), session->config.consoles,
            static_cast<std::uint32_t>(seed), static_cast<std::uint32_t>(seed >> 32)))
        return Fail(session, PK_E_ROM, md_last_error());
    return PK_OK;
}

void pk_reset(pk_session *session)
{
    if (Loaded(session))
        md_reset();
}

pk_cpu pk_running_cpu(const pk_session *session)
{
    return Loaded(session) && md_cpu_jit() ? PK_CPU_JIT : PK_CPU_INTERPRETER;
}

void pk_set_clock(pk_session *session, const int32_t clock[6])
{
    if (Loaded(session) && clock)
        md_set_clock(clock[0], clock[1], clock[2], clock[3], clock[4], clock[5]);
}

const char *pk_error(const pk_session *session)
{
    return session ? session->error.c_str() : "There is no session.";
}

void pk_set_input(pk_session *session, int seat, uint32_t packed)
{
    if (Loaded(session))
        md_set_input(seat, ~packed & 0x0FFF, (packed & PenDown) != 0, (packed >> 13) & 0xFF, (packed >> 21) & 0xFF);
}

pk_result pk_run_frame(pk_session *session)
{
    if (!Loaded(session))
        return PK_E_ARGUMENT;
    if (!md_run_frame())
        return Fail(session, PK_E_FAULT, md_last_error());
    for (int seat = 0; seat < session->config.consoles; ++seat)
        if (md_stopped(seat))
            return Fail(session, PK_E_STOPPED, "The game switched the console off.");
    return PK_OK;
}

void pk_set_view(pk_session *session, int seat)
{
    if (Loaded(session))
        md_set_visible_player(seat);
}

int pk_screens(const pk_session *session, int seat, const uint32_t **top, const uint32_t **bottom)
{
    return Loaded(session) && top && bottom ? md_screens(seat, top, bottom) : 0;
}

int pk_audio_read(pk_session *session, int16_t *dst, int frames)
{
    return Loaded(session) ? md_audio_read_into(dst, frames) : 0;
}

size_t pk_save_size(const pk_session *session, int seat)
{
    return Loaded(session) ? md_save_size(seat) : 0;
}

uint32_t pk_save_generation(const pk_session *session, int seat)
{
    return Loaded(session) ? md_save_generation(seat) : 0;
}

pk_result pk_save_copy(const pk_session *session, int seat, uint8_t *dst, size_t size)
{
    if (!Loaded(session) || !dst)
        return PK_E_ARGUMENT;
    if (!size || size != md_save_size(seat))
        return PK_E_SAVE_SIZE;
    std::memcpy(dst, md_save_data(seat), size);
    return PK_OK;
}

pk_result pk_save_import(pk_session *session, int seat, const uint8_t *data, size_t size)
{
    if (!Loaded(session) || !data)
        return PK_E_ARGUMENT;
    if (!size || size != md_save_size(seat) || !md_import_save(seat, data, static_cast<std::uint32_t>(size)))
        return Fail(session, PK_E_SAVE_SIZE, "The save is not the size this game uses.");
    return PK_OK;
}

size_t pk_state_size(pk_session *session)
{
    if (!Loaded(session) || session->config.consoles != 1)
        return 0;
    // The size of a game's state does not change, so it is measured once.
    if (!session->stateBytes)
        session->stateBytes = md_export_console(0, nullptr, 0);
    return session->stateBytes ? sizeof(StateHeader) + session->stateBytes : 0;
}

size_t pk_state_write(pk_session *session, uint8_t *dst, size_t capacity)
{
    const std::size_t size = pk_state_size(session);
    if (!size || !dst || capacity < size)
        return 0;
    const std::uint32_t payload = md_export_console(0, dst + sizeof(StateHeader), static_cast<std::uint32_t>(size - sizeof(StateHeader)));
    if (!payload)
    {
        session->error = "The state could not be made.";
        return 0;
    }
    StateHeader header {};
    std::memcpy(header.magic, StateMagic, sizeof(StateMagic));
    header.headerBytes = sizeof(StateHeader);
    std::strncpy(header.abi, StateAbi, sizeof(header.abi) - 1);
    std::strncpy(header.build, POCKET_CORE_BUILD "|" POCKET_CORE_REVISION, sizeof(header.build) - 1);
    header.cpu = static_cast<std::uint32_t>(pk_running_cpu(session));
    header.payloadBytes = payload;
    std::memcpy(header.game, session->game, sizeof(header.game));
    header.payloadHash = XXH3_64bits(dst + sizeof(StateHeader), payload);
    header.headerHash = HeaderHash(header);
    std::memcpy(dst, &header, sizeof(header));
    return sizeof(StateHeader) + payload;
}

pk_result pk_state_read(pk_session *session, const uint8_t *data, size_t size)
{
    if (!Loaded(session) || session->config.consoles != 1 || !data)
        return PK_E_ARGUMENT;
    StateHeader header;
    if (size < sizeof(header) || size > MaximumStateBytes)
        return Fail(session, PK_E_STATE_DAMAGED, "The state is not complete.");
    std::memcpy(&header, data, sizeof(header));
    if (std::memcmp(header.magic, StateMagic, sizeof(StateMagic)) != 0)
        return Fail(session, PK_E_STATE_DAMAGED, "This is not a state.");
    header.abi[sizeof(header.abi) - 1] = '\0';
    // The ABI's name comes first: another format may have another header.
    if (std::strcmp(header.abi, StateAbi) != 0)
        return Fail(session, PK_E_STATE_VERSION, "The state was made by another version.");
    const std::uint8_t* payload = data + sizeof(header);
    if (header.headerBytes != sizeof(header) || header.headerHash != HeaderHash(header)
        || header.payloadBytes != size - sizeof(header) || header.payloadHash != XXH3_64bits(payload, header.payloadBytes))
        return Fail(session, PK_E_STATE_DAMAGED, "The state is damaged.");
    if (std::memcmp(header.game, session->game, sizeof(header.game)) != 0)
        return Fail(session, PK_E_STATE_GAME, "The state belongs to another game.");
    if (header.cpu != static_cast<std::uint32_t>(pk_running_cpu(session)))
        return Fail(session, PK_E_STATE_CPU, "The state was made in the other CPU mode.");

    // Reading changes the console as it goes, so what runs now is kept until the new one is in.
    const std::size_t backupBytes = pk_state_size(session) - sizeof(header);
    std::unique_ptr<std::uint8_t[]> backup(new (std::nothrow) std::uint8_t[backupBytes]);
    if (!backup)
        return Fail(session, PK_E_MEMORY, "There is not enough memory to load a state.");
    const std::uint32_t kept = md_export_console(0, backup.get(), static_cast<std::uint32_t>(backupBytes));
    if (!kept)
        return Fail(session, PK_E_MEMORY, "The running game could not be kept.");
    if (md_import_console(0, payload, header.payloadBytes))
        return PK_OK;
    if (!md_import_console(0, backup.get(), kept))
        return Fail(session, PK_E_FAULT, "The state did not load and the running game could not be put back.");
    return Fail(session, PK_E_STATE_DAMAGED, "The state did not load.");
}

uint32_t pk_radio_received(const pk_session *session, int seat)
{
    return Loaded(session) ? md_mp_packets_received(seat) : 0;
}

uint32_t pk_state_hash(const pk_session *session)
{
    return Loaded(session) ? md_state_hash() : 0;
}

uint32_t pk_frame(const pk_session *session)
{
    return Loaded(session) ? md_frame(0) : 0;
}
