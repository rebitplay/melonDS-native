// Run two instances with the same QA game. See tests/room.sh.
#include "pocket_core.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <random>
#include <thread>
#include <vector>
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using Packet = std::array<uint32_t, PK_LINK_WORDS>;

static uint32_t input(int seat, int frame)
{
    if (!seat && frame >= 80 && frame < 92) return 1024; // host X
    if (seat && frame >= 162 && frame < 175) return 2048; // client Y
    if (seat && frame >= 300 && frame % 100 < 9 && frame < 620) return 1;
    if (!seat && frame >= 680 && frame < 690) return 1;
    if (frame >= 750 && frame % 30 < 14)
        return 4096u | ((seat*90+frame%80) << 13) | ((frame%130) << 21) | (16u << seat);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 7) return 2;
    int seat = std::atoi(argv[2]), frames = std::atoi(argv[3]), port = std::atoi(argv[4]);
    int loss = std::atoi(argv[5]), outage = std::atoi(argv[6]);
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<uint8_t> rom(std::istreambuf_iterator<char>(in), {});
    pk_config config {sizeof(pk_config), 2, PK_CPU_INTERPRETER, {2026,1,1}, 12345};
    auto* core = pk_create(&config);
    uint8_t id[32] {};
    if (pk_load(core, rom.data(), rom.size(), id) != PK_OK) return 3;
    pk_set_view(core, seat);
    auto* link = pk_link_create();
    int fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
    sockaddr_in addr {AF_INET, htons(port+seat), {htonl(INADDR_LOOPBACK)}, {}};
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr))) return 4;
    addr.sin_port = htons(port+1-seat);
    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr))) return 5;
    std::minstd_rand rng(42+seat);
    std::multimap<Clock::time_point, Packet> queue;
    Packet packet;
    int sent = 0, dropped = 0, waits = 0, last = -1;
    auto start = Clock::now(), next = start, sendAt = start, back = start;
    while (Clock::now() - start < 3min)
    {
        int n = pk_link_frame(link);
        auto now = Clock::now();
        if (seat && n >= 445 && outage) {
            back = now + std::chrono::seconds(outage);
            outage = 0;
        }
        if (n < frames) pk_link_sample(link, input(seat,n+2));
        if (now >= sendAt && now >= back && pk_link_packet(link, packet.data())) {
            ++sent;
            if (int(rng()%100) < loss) ++dropped;
            else queue.emplace(now + (loss ? int(5+rng()%34)*1ms : 0ms), packet);
            sendAt = now + 8ms;
        }
        while (!queue.empty() && queue.begin()->first <= now) {
            if (now >= back) send(fd,queue.begin()->second.data(),sizeof(packet),0);
            queue.erase(queue.begin());
        }
        while (recv(fd,packet.data(),sizeof(packet),0) == sizeof(packet))
            if (now >= back) pk_link_receive(link, packet.data());
        if (n == frames && now >= next+500ms) {
            printf("seat %d frames %d ms %lld sampled %d dropped %d polls_waiting %d\n",seat,n,
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(now-start).count(),sent,dropped,waits);
            pk_destroy(core);
            pk_link_destroy(link);
            close(fd);
            return 0;
        }
        uint32_t us, them;
        int ok = pk_link_inputs(link, &us, &them);
        if (ok < 0) return 6;
        if (ok == 0 || now < next || n == frames) {
            if (ok == 0 && last != n) ++waits;
            last = n;
            std::this_thread::sleep_for(1ms);
            continue;
        }
        if (us != input(seat,n) || them != input(1-seat,n)) return 7;
        pk_set_input(core, seat, us);
        pk_set_input(core, 1-seat, them);
        if (pk_run_frame(core) != PK_OK) return 8;
        int16_t audio[4096];
        if (seat == 0) pk_audio_read(core,audio,2048);
        uint32_t hash = 0;
        if ((n+1)%PK_LINK_INTERVAL == 0) {
            hash = pk_state_hash(core);
            printf("frame %d hash %08x radio %u %u\n", n+1,hash,pk_radio_received(core,0),pk_radio_received(core,1));
            fflush(stdout);
        }
        pk_link_commit(link, hash);
        next = now + std::chrono::nanoseconds(PK_FRAME_NANOSECONDS);
        sendAt = now;
    }
    return 9;
}
