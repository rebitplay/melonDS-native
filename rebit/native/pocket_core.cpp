#include "pocket_core.h"

#include "rebit_melonds_dual.h"

#include <string>

#ifndef POCKET_CORE_BUILD
#define POCKET_CORE_BUILD "core-dev"
#endif
#ifndef POCKET_CORE_REVISION
#define POCKET_CORE_REVISION "unknown"
#endif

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
