#include "runtime_internal.h"

#include <cstdint>
#include <cstring>

#ifdef REBIT_MELONDS_DUAL_NATIVE_JIT
#include "ARMJIT_Memory.h"

#include <sys/mman.h>
#include <unistd.h>
#endif

namespace rebit
{

#ifdef REBIT_MELONDS_DUAL_NATIVE_JIT
namespace
{

// The JIT keeps its code in a static array (ARMJIT_Global), so the probe uses the same kind of memory.
alignas(16384) std::uint8_t CodePage[16384];

const char* Probe()
{
#if defined(__aarch64__)
    constexpr std::uint32_t code[] = {0x52800540, 0xD65F03C0}; // mov w0, #42; ret
#elif defined(__x86_64__)
    constexpr std::uint8_t code[] = {0xB8, 42, 0, 0, 0, 0xC3}; // mov eax, 42; ret
#else
    return "no code generator for this processor";
#endif
    if (!melonDS::ARMJIT_Memory::IsFastMemSupported())
        return "unsupported memory page size";
    if (mprotect(CodePage, sizeof(CodePage), PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        return "the system does not allow generated code";
    std::memcpy(CodePage, code, sizeof(code));
    __builtin___clear_cache(reinterpret_cast<char*>(CodePage), reinterpret_cast<char*>(CodePage) + sizeof(code));
    const int answer = reinterpret_cast<int (*)()>(CodePage)();
    mprotect(CodePage, sizeof(CodePage), PROT_READ | PROT_WRITE);
    return answer == 42 ? nullptr : "generated code gave a wrong answer";
}

}
#endif

const char* JitProblem() noexcept
{
#ifdef REBIT_MELONDS_DUAL_NATIVE_JIT
    static const char* const problem = Probe();
    return problem;
#else
    return "this build has no JIT";
#endif
}

}
