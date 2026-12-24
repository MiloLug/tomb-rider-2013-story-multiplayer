#pragma once
#include <stddef.h>
#include <stdint.h>

// The flat C API of the game's own steam_api.dll; the game initialises Steam and pumps callbacks.
// Every call belongs on the thread that runs SteamAPI_RunCallbacks.
namespace steam {

struct Friend {
    uint64_t id;
    wchar_t name[64];
    bool inGame;  // false also when the friend hides game details
};

struct Session {
    uint8_t active, connecting, error, relay;
    int32_t bytesQueued, packetsQueued;
    uint32_t remoteIp;
    uint16_t remotePort;
};

// Safe to repeat until it returns true.
bool Init();
int ListFriends(Friend* out, int max);  // friends in this game first, then other online friends
bool IsFriend(uint64_t id);
void Name(uint64_t id, wchar_t* out, size_t chars);
void Send(uint64_t to, const void* data, uint32_t size, bool reliable);
bool Read(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size);
void SendPose(uint64_t to, const void* data, uint32_t size);
bool ReadPose(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size);
// Channel 9, reliable and in order: one event of the shared world per message.
void SendEvent(uint64_t to, const void* data, uint32_t size);
bool ReadEvent(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size);
// Channel 10, unreliable: NPC lists.
void SendNpcs(uint64_t to, const void* data, uint32_t size);
bool ReadNpcs(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size);
uint64_t Self();  // 0 until Init succeeded
void Accept(uint64_t id);
bool GetSession(uint64_t id, Session* out);
uint64_t TakeRequest();  // pop next queued friend request; 0 when empty

}  // namespace steam
