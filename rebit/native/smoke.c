/* Links the whole core through its C header, from C, and checks who it says it is. */
#include "pocket_core.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *identity = pk_identity();
    printf("%u %s jit=%d\n", pk_api_version(), identity, pk_has_jit());
    return pk_api_version() == PK_API_VERSION && strstr(identity, "|melonds-dual-parallel-1|") ? 0 : 1;
}
