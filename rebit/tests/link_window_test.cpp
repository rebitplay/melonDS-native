// Exercise the actual lockstep input history and hash barrier without an emulator.
#include "pocket_core.h"
#include <array>
#include <cstdio>
#include <cstdlib>

using Packet = std::array<uint32_t, PK_LINK_WORDS>;
static void check(bool value) { if (!value) std::abort(); }

static void run(unsigned mismatch)
{
    pk_link* link = pk_link_create();
    check(link != nullptr);
    Packet packet {}, old {};
    for (uint32_t frame = 0; frame <= 65 * PK_LINK_INTERVAL; ++frame)
    {
        const auto index = frame / PK_LINK_INTERVAL;
        pk_link_sample(link, frame + 2);
        check(pk_link_packet(link, packet.data()) && packet[0] == frame + 2);
        uint32_t local = 0, remote = 0;
        if (frame && frame % PK_LINK_INTERVAL == 0)
        {
            check(packet[1] == frame && packet[2] == 0x10000U + index);
            // A delayed or missing hash cannot release the barrier, even after many wraps.
            for (int i = 0; i < 4; ++i) {
                pk_link_receive(link, old.data());
                check(pk_link_inputs(link, &local, &remote) == 0);
            }
            if (mismatch == index) packet[2] ^= 1;
        }
        pk_link_receive(link, packet.data());
        pk_link_receive(link, packet.data());
        pk_link_receive(link, old.data());
        int result = pk_link_inputs(link, &local, &remote);
        if (mismatch && frame == mismatch * PK_LINK_INTERVAL)
        {
            check(result < 0);
            std::printf("rejected mismatch at interval %u frame %u\n", index, frame);
            pk_link_destroy(link);
            return;
        }
        check(result == 1);
        check(local == (frame < 2 ? 0 : frame) && local == remote);
        old = packet;
        pk_link_commit(link, 0x10000U + (frame + 1) / PK_LINK_INTERVAL);
    }
    check(!mismatch);
    pk_link_destroy(link);
    std::puts("matched 65 barriers, including 15/16/17 and 32/48/64");
}

int main()
{
    for (auto mismatch : {0u, 15u, 16u, 17u, 32u, 48u, 64u}) run(mismatch);
}
