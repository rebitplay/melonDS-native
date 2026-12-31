/*
 * Drives pocket_core.h as an app does, with the generated test game.
 *   core_test <game.nds> <mode>
 * Modes: graphics, interpreter, jit, no-exec (the system refuses generated code), no-space (no room for fast
 * memory), stall (consoles that stand still), crash. Each is its own process.
 */
#include "pocket_core.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <dirent.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(condition) \
    do { \
        if (!(condition)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); std::exit(1); } \
    } while (0)

using Bytes = std::vector<std::uint8_t>;
constexpr std::uint32_t KeyA = 1, KeyStart = 1 << 3;
std::vector<std::string> Messages;

Bytes Read(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

pk_session* Create(int cpu, int consoles = 1)
{
    pk_config config {};
    config.size = sizeof(config);
    config.consoles = consoles;
    config.cpu = cpu;
    const int32_t clock[6] = {2026, 12, 31, 10, 20, 30};
    std::copy(clock, clock + 6, config.clock);
    return pk_create(&config);
}

pk_session* Load(const Bytes& rom, int cpu, std::uint8_t game = 1, int consoles = 1)
{
    pk_session* session = Create(cpu, consoles);
    CHECK(session);
    std::uint8_t id[PK_GAME_ID_BYTES] = {game};
    CHECK(pk_load(session, rom.data(), rom.size(), id) == PK_OK);
    return session;
}

void Run(pk_session* session, int frames, std::uint32_t input = 0)
{
    for (int seat = 0; seat < 2; ++seat) pk_set_input(session, seat, input);
    for (int frame = 0; frame < frames; ++frame) CHECK(pk_run_frame(session) == PK_OK);
}

/* A fixed script of buttons and touches. */
std::uint32_t Script(pk_session* session, int frames)
{
    for (int frame = 0; frame < frames; ++frame)
    {
        std::uint32_t input = (frame / 7) % 2 ? KeyA : 0;
        if ((frame / 20) % 3 == 1) input |= (1U << 12) | ((frame * 3U % 256) << 13) | ((frame * 5U % 192) << 21);
        pk_set_input(session, 0, input);
        CHECK(pk_run_frame(session) == PK_OK);
    }
    return pk_state_hash(session);
}

std::uint32_t Pixel(pk_session* session, bool lower)
{
    const std::uint32_t *top, *bottom;
    CHECK(pk_screens(session, 0, &top, &bottom));
    return (lower ? bottom : top)[96 * PK_SCREEN_WIDTH + 128] & 0xFFFFFF;
}

Bytes Save(pk_session* session)
{
    Bytes save(pk_save_size(session, 0));
    CHECK(pk_save_copy(session, 0, save.data(), save.size()) == PK_OK);
    return save;
}

Bytes State(pk_session* session)
{
    Bytes state(pk_state_size(session));
    state.resize(pk_state_write(session, state.data(), state.size()));
    CHECK(!state.empty());
    return state;
}

// All bytes of both screens, including alpha. Captured from the original
// software renderer (bd17c371), independently with the interpreter and JIT.
void Graphics(const Bytes& rom)
{
    for (int cpu : {PK_CPU_INTERPRETER, PK_CPU_JIT})
    {
        pk_session* session = Load(rom, cpu);
        std::uint64_t hash = 1;
        for (int frame = 0; frame < 80; ++frame)
        {
            Run(session, 1, frame % 20 < 6 ? KeyA : 0);
            const std::uint32_t *top, *bottom;
            CHECK(pk_screens(session, 0, &top, &bottom));
            for (auto* screen : {top, bottom})
            {
                const auto* bytes = reinterpret_cast<const std::uint8_t*>(screen);
                for (int i = 0; i < PK_SCREEN_WIDTH * PK_SCREEN_HEIGHT * 4; ++i)
                    hash = (hash ^ bytes[i]) * 1099511628211ULL;
            }
        }
        CHECK(hash == 0x631b93d7eea58190ULL);
        pk_destroy(session);
    }
}

void Play(const Bytes& rom, int cpu)
{
    CHECK(!pk_create(nullptr));
    pk_session* session = Load(rom, cpu);
    CHECK(!Create(cpu)); // one at a time
    CHECK(pk_running_cpu(session) == (cpu == PK_CPU_JIT ? PK_CPU_JIT : PK_CPU_INTERPRETER));

    // picture: blue above, orange below, green while A is held
    Run(session, 30);
    const std::uint32_t top = Pixel(session, false), bottom = Pixel(session, true);
    CHECK((top & 0xFF) > 0xE0 && (top >> 16) < 0x40);
    CHECK((bottom >> 16) > 0xE0 && (bottom & 0xFF) < 0x80);
    Run(session, 3, KeyA);
    CHECK(((Pixel(session, false) >> 8) & 0xFF) > 0xE0 && (Pixel(session, false) >> 16) < 0x80);

    // sound: about 802 frames of a square wave for each picture
    std::vector<std::int16_t> sound(PK_AUDIO_RATE * 4);
    while (pk_audio_read(session, sound.data(), PK_AUDIO_RATE)) {}
    int heard = 0, loudest = 0;
    for (int frame = 0; frame < 60; ++frame)
    {
        Run(session, 1);
        const int count = pk_audio_read(session, sound.data() + heard * 2, 2000);
        for (int i = 0; i < count; ++i) loudest = std::max(loudest, std::abs(static_cast<int>(sound[(heard + i) * 2])));
        heard += count;
    }
    CHECK(heard > 47900 && heard < 48400);
    CHECK(loudest > 500);

    // battery save: counted, copied, kept over a reset, refused in another size
    CHECK(pk_save_size(session, 0) == 8192);
    const auto generation = pk_save_generation(session, 0);
    Run(session, 10);
    CHECK(pk_save_generation(session, 0) == generation);
    Run(session, 5, KeyStart);
    CHECK(pk_save_generation(session, 0) != generation);
    const Bytes save = Save(session);
    CHECK(save[0] == 'R');
    pk_reset(session);
    Run(session, 30);
    CHECK(Save(session) == save);
    CHECK(pk_save_import(session, 0, save.data(), save.size() - 1) == PK_E_SAVE_SIZE);
    CHECK(pk_save_import(session, 0, save.data(), 0) == PK_E_SAVE_SIZE);

    // states: the same future after loading, any number of times
    Script(session, 50);
    const Bytes state = State(session);
    const auto future = Script(session, 200);
    for (int round = 0; round < 3; ++round)
    {
        CHECK(pk_state_read(session, state.data(), state.size()) == PK_OK);
        CHECK(Script(session, 200) == future);
    }

    // refused states leave the running game alone
    const auto running = pk_state_hash(session);
    const auto refused = [&](Bytes bytes, pk_result why) {
        CHECK(pk_state_read(session, bytes.data(), bytes.size()) == why);
        CHECK(*pk_error(session));
        CHECK(pk_state_hash(session) == running);
    };
    Bytes changed = state;
    changed[changed.size() / 2] ^= 1;
    refused(changed, PK_E_STATE_DAMAGED);
    changed = state;
    changed[40] ^= 1; // in the header
    refused(changed, PK_E_STATE_DAMAGED);
    changed = state;
    changed[8 + std::strlen("pocket-state-")] = '0'; // another ABI
    refused(changed, PK_E_STATE_VERSION);
    refused(Bytes(state.begin(), state.end() - 100), PK_E_STATE_DAMAGED);
    refused(Bytes(state.begin(), state.begin() + 20), PK_E_STATE_DAMAGED);
    refused(Bytes(100000, 0x5A), PK_E_STATE_DAMAGED);
    pk_destroy(session);

    session = Load(rom, cpu, 2);
    Run(session, 5);
    const auto other = pk_state_hash(session);
    CHECK(pk_state_read(session, state.data(), state.size()) == PK_E_STATE_GAME);
    CHECK(pk_state_hash(session) == other);
    pk_destroy(session);

    session = Load(rom, cpu == PK_CPU_JIT ? PK_CPU_INTERPRETER : PK_CPU_JIT);
    CHECK(pk_state_read(session, state.data(), state.size()) == PK_E_STATE_CPU);
    pk_destroy(session);

    // a save brought into a new session, before the first frame
    session = Load(rom, cpu);
    CHECK(pk_save_import(session, 0, save.data(), save.size()) == PK_OK);
    Run(session, 30);
    CHECK(Save(session) == save);
    pk_destroy(session);

    // the same input gives the same console, and so does a session after it
    session = Load(rom, cpu);
    const auto first = Script(session, 300);
    pk_destroy(session);
    session = Load(rom, cpu);
    CHECK(Script(session, 300) == first);
    pk_destroy(session);
    std::printf("hash after 300 frames: %u\n", first);

    // files that are no games
    session = Create(cpu);
    const std::uint8_t id[PK_GAME_ID_BYTES] = {};
    CHECK(pk_load(session, rom.data(), 100, id) == PK_E_ROM);
    Bytes text(8192, 'x');
    CHECK(pk_load(session, text.data(), text.size(), id) == PK_E_ROM);
    CHECK(pk_run_frame(session) == PK_E_ARGUMENT);
    pk_destroy(session);
}

/* Without the JIT the game still runs, and only an explicit wish for the JIT is refused. */
void WithoutJit(const Bytes& rom)
{
    pk_session* session = Create(PK_CPU_JIT);
    std::uint8_t id[PK_GAME_ID_BYTES] = {1};
    if (pk_jit_problem())
        CHECK(pk_load(session, rom.data(), rom.size(), id) == PK_E_NO_JIT);
    pk_destroy(session);
    session = Load(rom, PK_CPU_AUTO);
    CHECK(pk_running_cpu(session) == PK_CPU_INTERPRETER);
    Script(session, 120);
    CHECK((Pixel(session, true) >> 16) > 0xE0);
    pk_destroy(session);
    CHECK(!Messages.empty()); // and it says so
}

void Sleep(int)
{
    timespec left {2, 600'000'000};
    while (nanosleep(&left, &left) != 0) {}
}

/* Two consoles, which get no processor for more than two seconds. */
void Stall(const Bytes& rom)
{
    pk_session* session = Load(rom, PK_CPU_INTERPRETER, 1, 2);
    CHECK(pk_state_size(session) == 0); // a slot is for one console
    signal(SIGUSR1, Sleep);
    Run(session, 60);
    const int self = static_cast<int>(syscall(SYS_gettid));
    DIR* tasks = opendir("/proc/self/task");
    while (const dirent* task = readdir(tasks))
        if (const int id = std::atoi(task->d_name); id && id != self)
            syscall(SYS_tgkill, getpid(), id, SIGUSR1);
    closedir(tasks);
    usleep(50'000);
    CHECK(pk_run_frame(session) == PK_E_FAULT);
    CHECK(pk_run_frame(session) == PK_E_FAULT); // and it stays so
    CHECK(*pk_error(session));
    pk_destroy(session);
}

/* A crash that is not the JIT's own ends the process, also while a console exists. */
void Crash(const Bytes& rom)
{
    pk_session* session = Load(rom, PK_CPU_JIT);
    Run(session, 10);
    for (const bool sent : {true, false})
    {
        const pid_t child = fork();
        if (!child)
        {
            const rlimit none {0, 0};
            setrlimit(RLIMIT_CORE, &none);
            alarm(5); // a handler that only returns would never end
            if (sent) kill(getpid(), SIGSEGV);
            else *reinterpret_cast<volatile int*>(0x8000000000000010ULL) = 1; // no mapping error: the address is no address
            _exit(0);
        }
        int status = 0;
        waitpid(child, &status, 0);
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
    }
    pk_destroy(session);
}

int main(int count, char** arguments)
{
    if (count != 3) return 2;
    const Bytes rom = Read(arguments[1]);
    const std::string mode = arguments[2];
    pk_set_log([](int level, const char* message, void*) { if (level > 1) Messages.emplace_back(message); }, nullptr);
    if (mode == "graphics") Graphics(rom);
    else if (mode == "interpreter") Play(rom, PK_CPU_INTERPRETER);
    else if (mode == "jit") Play(rom, PK_CPU_JIT);
    else if (mode == "stall") Stall(rom);
    else if (mode == "crash") Crash(rom);
    else if (mode == "no-exec")
    {
        if (prctl(65 /* PR_SET_MDWE */, 1 /* MDWE_REFUSE_EXEC_GAIN */, 0, 0, 0) != 0)
        {
            std::puts("skipped: this kernel cannot refuse generated code");
            return 0;
        }
        WithoutJit(rom);
    }
    else if (mode == "no-space")
    {
        const rlimit limit {2ULL << 30, 2ULL << 30};
        CHECK(setrlimit(RLIMIT_AS, &limit) == 0);
        WithoutJit(rom);
    }
    else return 2;
    std::printf("%s: ok\n", mode.c_str());
}
