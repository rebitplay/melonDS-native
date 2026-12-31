#include "pocket_core.h"

#include <array>
#include <new>

namespace
{
constexpr uint32_t Delay = 2, History = PK_LINK_WORDS - 3, Window = 16;
constexpr uint32_t Limit = 60 * 60 * 24 * 60; // keep all index arithmetic bounded
struct Sample
{
    uint32_t frame = UINT32_MAX, value = 0;
};
}

struct pk_link
{
    std::array<uint32_t, Window> local {};
    std::array<Sample, Window> remote {};
    uint32_t frame = 0, newest = 1;
    uint32_t hashFrame = 0, hash = 0;
    uint32_t peerFrame = 0, peerHash = 0;
    bool failed = false;
};

pk_link *pk_link_create() { return new (std::nothrow) pk_link; }
void pk_link_destroy(pk_link *link) { delete link; }
uint32_t pk_link_frame(const pk_link *link) { return link->frame; }
int pk_link_needs_sample(const pk_link *link) { return link->newest < link->frame + Delay; }

void pk_link_sample(pk_link *link, uint32_t input)
{
    if (pk_link_needs_sample(link))
        link->local[++link->newest % Window] = input;
}

int pk_link_packet(const pk_link *link, uint32_t *packet)
{
    if (link->newest < Delay) return 0;
    packet[0] = link->newest;
    packet[1] = link->hashFrame;
    packet[2] = link->hash;
    for (uint32_t i = 0; i < History; ++i)
        packet[3+i] = i <= link->newest ? link->local[(link->newest-i) % Window] : 0;
    return 1;
}

void pk_link_receive(pk_link *link, const uint32_t *packet)
{
    const uint32_t last = packet[0], at = packet[1];
    // The peer can consume our latest sample and queue two more frames.
    if (last < Delay || last > link->newest + Delay + 1 || at > last || at % PK_LINK_INTERVAL)
        return;
    if (at && at >= link->peerFrame)
    {
        if (at == link->peerFrame && packet[2] != link->peerHash) link->failed = true;
        link->peerFrame = at;
        link->peerHash = packet[2];
    }
    for (uint32_t i = 0; i < History && i + Delay <= last && last-i >= link->frame; ++i)
    {
        auto& sample = link->remote[(last-i) % Window];
        uint32_t value = packet[3+i];
        if (value >> 29 || ((value >> 21) & 255) >= PK_SCREEN_HEIGHT ||
            (sample.frame == last-i && sample.value != value))
            link->failed = true;
        sample = {last-i, value};
    }
}

int pk_link_inputs(const pk_link *link, uint32_t *local, uint32_t *remote)
{
    if (link->failed || link->frame >= Limit) return -1;
    if (link->frame && link->frame == link->hashFrame)
    {
        if (link->peerFrame < link->frame) return 0;
        if (link->peerFrame != link->frame || link->hash != link->peerHash) return -1;
    }
    const auto& sample = link->remote[link->frame % Window];
    if (pk_link_needs_sample(link) || (link->frame >= Delay && sample.frame != link->frame)) return 0;
    *local = link->local[link->frame % Window];
    *remote = link->frame < Delay ? 0 : sample.value;
    return 1;
}

void pk_link_commit(pk_link *link, uint32_t hash)
{
    if (++link->frame % PK_LINK_INTERVAL == 0)
    {
        link->hashFrame = link->frame;
        link->hash = hash;
    }
}
