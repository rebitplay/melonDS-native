#ifndef REBIT_MELONDS_DUAL_RUNTIME_INTERNAL_H
#define REBIT_MELONDS_DUAL_RUNTIME_INTERNAL_H

#include "rebit_melonds_dual.h"

#include <atomic>
#include <cstdint>

namespace melonDS { class LocalMP; }

namespace rebit
{

struct SlotContext
{
    int id = 0;
    std::atomic<bool> stopped {false};
    std::uint64_t packetsSent = 0;
    std::uint64_t packetsReceived = 0;
    std::uint64_t commands = 0;
    std::uint64_t replies = 0;
    std::uint64_t multiplayerCalls = 0;
    std::uint64_t replyBaseline = 0;
    bool awaitingReplies = false;
    // Counts every change of the battery save. The bytes themselves stay in the cartridge.
    std::uint32_t saveGeneration = 0;
};

enum class MultiplayerOperation : std::uint8_t
{
    Begin,
    End,
    SendPacket,
    RecvPacket,
    SendCommand,
    SendReply,
    SendAck,
    RecvHostPacket,
    RecvReplies,
#ifndef REBIT_MELONDS_DUAL_COOPERATIVE
    CompleteFrame,
#endif
};

int InstanceId(void* userdata) noexcept;
SlotContext* Context(void* userdata) noexcept;
melonDS::LocalMP* LocalMultiplayer() noexcept;
#ifdef REBIT_MELONDS_DUAL_COOPERATIVE
bool MultiplayerPacketsReady(void* userdata) noexcept;
bool MultiplayerRepliesReady(void* userdata) noexcept;
void RequestMultiplayerYield(void* userdata) noexcept;
#endif
bool EnterMultiplayerTurn(void* userdata, MultiplayerOperation operation) noexcept;
void LeaveMultiplayerTurn(void* userdata, bool scheduled) noexcept;
bool DeferMultiplayerReceivePoll(void* userdata, MultiplayerOperation operation) noexcept;
void NoteMultiplayerCommand(void* userdata) noexcept;
void NoteMultiplayerReply() noexcept;
void QueueExternalMultiplayerPacket(int instance, std::uint8_t type, std::uint16_t aid,
                                    const std::uint8_t* data, std::uint32_t length,
                                    std::uint64_t timestamp) noexcept;
void SignalStopped(void* userdata) noexcept;
extern md_log_callback LogSink;
extern void* LogUser;
void NoteSaveChanged(void* userdata) noexcept;
// Null when generated code can run here; otherwise why not.
const char* JitProblem() noexcept;

}

#endif
