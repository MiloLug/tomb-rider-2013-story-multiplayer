#include "platform/steam.h"

#include <windows.h>

#include "platform/log.h"
#include "core/peers.h"

// Signatures and layouts: Steamworks SDK 1.42, whose export list matches this steam_api.dll.
namespace steam {
namespace {

#define STEAM_FUNCTIONS(X)                                                                  \
    X(void*, SteamClient, ())                                                               \
    X(int32_t, SteamAPI_GetHSteamUser, ())                                                  \
    X(int32_t, SteamAPI_GetHSteamPipe, ())                                                  \
    X(void, SteamAPI_RegisterCallback, (void*, int))                                        \
    X(void*, SteamAPI_ISteamClient_GetISteamUser, (void*, int32_t, int32_t, const char*))   \
    X(void*, SteamAPI_ISteamClient_GetISteamFriends, (void*, int32_t, int32_t, const char*)) \
    X(void*, SteamAPI_ISteamClient_GetISteamNetworking, (void*, int32_t, int32_t, const char*)) \
    X(void*, SteamAPI_ISteamClient_GetISteamUtils, (void*, int32_t, const char*))           \
    X(uint64_t, SteamAPI_ISteamUser_GetSteamID, (void*))                                    \
    X(uint32_t, SteamAPI_ISteamUtils_GetAppID, (void*))                                     \
    X(int, SteamAPI_ISteamFriends_GetFriendCount, (void*, int))                             \
    X(uint64_t, SteamAPI_ISteamFriends_GetFriendByIndex, (void*, int, int))                 \
    X(int, SteamAPI_ISteamFriends_GetFriendPersonaState, (void*, uint64_t))                 \
    X(const char*, SteamAPI_ISteamFriends_GetFriendPersonaName, (void*, uint64_t))          \
    X(bool, SteamAPI_ISteamFriends_GetFriendGamePlayed, (void*, uint64_t, void*))           \
    X(bool, SteamAPI_ISteamFriends_HasFriend, (void*, uint64_t, int))                       \
    X(bool, SteamAPI_ISteamNetworking_SendP2PPacket, (void*, uint64_t, const void*, uint32_t, int, int)) \
    X(bool, SteamAPI_ISteamNetworking_IsP2PPacketAvailable, (void*, uint32_t*, int))        \
    X(bool, SteamAPI_ISteamNetworking_ReadP2PPacket, (void*, void*, uint32_t, uint32_t*, uint64_t*, int)) \
    X(bool, SteamAPI_ISteamNetworking_AcceptP2PSessionWithUser, (void*, uint64_t))          \
    X(bool, SteamAPI_ISteamNetworking_GetP2PSessionState, (void*, uint64_t, Session*))

#define DECLARE(result, name, args) result (*name) args;
STEAM_FUNCTIONS(DECLARE)
#undef DECLARE

constexpr int kFriendFlagImmediate = 0x04;
constexpr int kSendUnreliable = 0;
constexpr int kSendReliable = 2;
constexpr int kChannel = 7;  // the game reads no Steam P2P channel
constexpr int kSessionRequestId = 1202;

struct FriendGameInfo {
    uint64_t gameId;  // app id in the low 24 bits
    uint32_t ip;
    uint16_t gamePort, queryPort;
    uint64_t lobby;
};
static_assert(sizeof(FriendGameInfo) == 24 && sizeof(Session) == 20, "Steam struct layout");

void* g_friends;
void* g_networking;
uint32_t g_appId;
uint64_t g_self;
coop::RequestQueue g_requests;
bool g_ready;

// The object steam_api.dll dispatches to. The table is filled by hand because MSVC, which built
// the dll, orders the two Run overloads the reverse of their declaration and this compiler does not.
struct Callback {
    const void* const* table;
    uint8_t flags;
    int id;
};
static_assert(offsetof(Callback, flags) == 4 && offsetof(Callback, id) == 8, "CCallbackBase layout");

void __thiscall RunCallResult(Callback*, void*, bool, uint64_t) {}
void __thiscall Run(Callback*, void* param) {
    const uint64_t id = *static_cast<const uint64_t*>(param);
    if (IsFriend(id) && !g_requests.Push(id)) Log("steam: session request queue full");
}
int __thiscall Size(Callback*) { return sizeof(uint64_t); }

const void* const g_table[] = {reinterpret_cast<const void*>(&RunCallResult), reinterpret_cast<const void*>(&Run),
                               reinterpret_cast<const void*>(&Size)};
Callback g_onRequest{g_table, 0, 0};

bool Resolve() {
    HMODULE dll = GetModuleHandleW(L"steam_api.dll");
    if (!dll) return false;
    bool all = true;
#define RESOLVE(result, name, args)                                                   \
    name = reinterpret_cast<result(*) args>(reinterpret_cast<void*>(GetProcAddress(dll, #name))); \
    if (!name) { Log("steam: missing export %s", #name); all = false; }
    STEAM_FUNCTIONS(RESOLVE)
#undef RESOLVE
    return all;
}

}  // namespace

bool Init() {
    if (g_ready) return true;
    static const bool resolved = Resolve();
    if (!resolved) return false;
    void* client = SteamClient();
    const int32_t user = SteamAPI_GetHSteamUser(), pipe = SteamAPI_GetHSteamPipe();
    if (!client || !user || !pipe) return false;

    void* self = SteamAPI_ISteamClient_GetISteamUser(client, user, pipe, "SteamUser019");
    void* utils = SteamAPI_ISteamClient_GetISteamUtils(client, pipe, "SteamUtils009");
    g_friends = SteamAPI_ISteamClient_GetISteamFriends(client, user, pipe, "SteamFriends015");
    g_networking = SteamAPI_ISteamClient_GetISteamNetworking(client, user, pipe, "SteamNetworking005");
    if (!self || !utils || !g_friends || !g_networking) {
        static bool told = false;
        if (!told) Log("steam: missing interface, user %p utils %p friends %p networking %p", self, utils,
                       g_friends, g_networking);
        told = true;
        return false;
    }

    g_appId = SteamAPI_ISteamUtils_GetAppID(utils);
    SteamAPI_RegisterCallback(&g_onRequest, kSessionRequestId);
    g_self = SteamAPI_ISteamUser_GetSteamID(self);
    g_ready = true;
    Log("steam: ready, app %u, self %llu, %d friends", g_appId,
        static_cast<unsigned long long>(g_self),
        SteamAPI_ISteamFriends_GetFriendCount(g_friends, kFriendFlagImmediate));
    return true;
}

void Name(uint64_t id, wchar_t* out, size_t chars) {
    const char* name = SteamAPI_ISteamFriends_GetFriendPersonaName(g_friends, id);
    out[0] = 0;
    if (name && !MultiByteToWideChar(CP_UTF8, 0, name, -1, out, int(chars))) out[chars - 1] = 0;
}

int ListFriends(Friend* out, int max) {
    const int total = SteamAPI_ISteamFriends_GetFriendCount(g_friends, kFriendFlagImmediate);
    int n = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < total && n < max; i++) {
            const uint64_t id = SteamAPI_ISteamFriends_GetFriendByIndex(g_friends, i, kFriendFlagImmediate);
            FriendGameInfo game{};
            const bool inGame = SteamAPI_ISteamFriends_GetFriendGamePlayed(g_friends, id, &game) &&
                                (game.gameId & 0xffffff) == g_appId;
            const bool online = SteamAPI_ISteamFriends_GetFriendPersonaState(g_friends, id) != 0;
            if (pass == 0 ? !inGame : (inGame || !online)) continue;
            out[n].id = id;
            out[n].inGame = inGame;
            Name(id, out[n].name, sizeof out[n].name / sizeof *out[n].name);
            n++;
        }
    }
    return n;
}

bool IsFriend(uint64_t id) { return SteamAPI_ISteamFriends_HasFriend(g_friends, id, kFriendFlagImmediate); }

void Send(uint64_t to, const void* data, uint32_t size, bool reliable) {
    SteamAPI_ISteamNetworking_SendP2PPacket(g_networking, to, data, size, reliable ? kSendReliable : kSendUnreliable,
                                            kChannel);
}

bool Read(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size) {
    uint32_t waiting = 0;
    if (!SteamAPI_ISteamNetworking_IsP2PPacketAvailable(g_networking, &waiting, kChannel)) return false;
    // A larger packet is truncated and fails the size check downstream.
    return SteamAPI_ISteamNetworking_ReadP2PPacket(g_networking, buffer, capacity, size, from, kChannel);
}

void SendPose(uint64_t to, const void* data, uint32_t size) {
    SteamAPI_ISteamNetworking_SendP2PPacket(g_networking, to, data, size, kSendUnreliable, kChannel + 1);
}
bool ReadPose(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size) {
    uint32_t waiting = 0;
    if (!SteamAPI_ISteamNetworking_IsP2PPacketAvailable(g_networking, &waiting, kChannel + 1)) return false;
    return SteamAPI_ISteamNetworking_ReadP2PPacket(g_networking, buffer, capacity, size, from, kChannel + 1);
}

void SendEvent(uint64_t to, const void* data, uint32_t size) {
    SteamAPI_ISteamNetworking_SendP2PPacket(g_networking, to, data, size, kSendReliable, kChannel + 2);
}
bool ReadEvent(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size) {
    uint32_t waiting = 0;
    if (!SteamAPI_ISteamNetworking_IsP2PPacketAvailable(g_networking, &waiting, kChannel + 2)) return false;
    return SteamAPI_ISteamNetworking_ReadP2PPacket(g_networking, buffer, capacity, size, from, kChannel + 2);
}

void SendNpcs(uint64_t to, const void* data, uint32_t size) {
    SteamAPI_ISteamNetworking_SendP2PPacket(g_networking, to, data, size, kSendUnreliable, kChannel + 3);
}
bool ReadNpcs(uint64_t* from, void* buffer, uint32_t capacity, uint32_t* size) {
    uint32_t waiting = 0;
    if (!SteamAPI_ISteamNetworking_IsP2PPacketAvailable(g_networking, &waiting, kChannel + 3)) return false;
    return SteamAPI_ISteamNetworking_ReadP2PPacket(g_networking, buffer, capacity, size, from, kChannel + 3);
}

uint64_t Self() { return g_self; }

void Accept(uint64_t id) { SteamAPI_ISteamNetworking_AcceptP2PSessionWithUser(g_networking, id); }

bool GetSession(uint64_t id, Session* out) {
    return SteamAPI_ISteamNetworking_GetP2PSessionState(g_networking, id, out);
}

uint64_t TakeRequest() {
    return g_requests.Pop();
}

}  // namespace steam
