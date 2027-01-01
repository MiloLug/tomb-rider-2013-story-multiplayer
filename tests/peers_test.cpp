#include <stdio.h>
#include "core/peers.h"
#include "core/scene.h"

using namespace coop;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

struct Envelope { uint64_t from, to; Packet packet; };
struct Network;
struct Endpoint { Network* net; uint64_t id; };
static void Send(void*, uint64_t, const Packet&);
struct Network {
    Endpoint endpoints[4]{{this, 1}, {this, 2}, {this, 3}, {this, 4}};
    Peers peers[4]{{Send, &endpoints[0]}, {Send, &endpoints[1]},
                   {Send, &endpoints[2]}, {Send, &endpoints[3]}};
    Envelope queue[128]{};
    int count = 0;
    uint32_t now = 1000;
    Snapshot samples[4]{};
    void Run(bool fire = false, int silent = -1) {
        now += 100;
        for (int i = 0; i < 4; ++i) if (i != silent) peers[i].Tick(now, fire && i == 0, samples[i]);
        for (int i = 0; i < count; ++i) {
            const auto& e = queue[i];
            if (e.to >= 1 && e.to <= 4 && int(e.to - 1) != silent)
                peers[e.to - 1].Receive(e.from, &e.packet, sizeof e.packet, now);
        }
        count = 0;
    }
    void Connect() {
        // All six edges, three simultaneous invitations at each endpoint.
        for (int i = 0; i < 4; ++i)
            for (int j = i + 1; j < 4; ++j) CHECK(peers[i].Call(j + 1, now));
        Run();
        for (auto& p : peers) while (auto* link = p.Ringing()) link->Accept(now);
        Run(); Run();
        for (auto& p : peers) CHECK(p.connected() == 3);
    }
};
static void Send(void* ctx, uint64_t to, const Packet& packet) {
    const auto& endpoint = *static_cast<Endpoint*>(ctx);
    CHECK(endpoint.net->count < 128);
    if (endpoint.net->count < 128)
        endpoint.net->queue[endpoint.net->count++] = {endpoint.id, to, packet};
}
static void Ignore(void*, uint64_t, const Packet&) {}

static void FriendsForAScene() {
    Network net;
    net.Connect();
    for (int i = 0; i < 4; ++i) {
        net.samples[i].flags = Playing;
        net.samples[i].instance = i + 1;
        net.samples[i].position[0] = float(i * 100);
        strcpy(net.samples[i].area, i == 3 ? "forest" : "village");
    }
    net.samples[2].flags |= Dead;
    net.Run();
    UnitOrigins origins;
    auto see = [&](uint64_t id, uint32_t now, bool playing = true) {
        SceneInput in{};
        in.now = now;
        in.playing = playing;
        SeeFriends(net.peers[0], net.samples[0], origins, in);
        for (const auto& f : in.friends) if (f.id == id) return f;
        return SceneFriend{};
    };
    const SceneFriend near = see(2, net.now);
    CHECK(near.present && near.position[0] == 100 && near.where == Where::elsewhere);
    // The second has loaded another unit first, so the same place has other coordinates there.
    net.samples[1].unit = 1;
    net.samples[1].origin[0] = 3000;
    net.Run();
    CHECK(see(2, net.now).where == Where::elsewhere);
    origins.count = 1;
    origins.units[0] = {1, {500, 7, 0}};
    CHECK(see(2, net.now).where == Where::here && see(2, net.now).position[0] == -2400 && see(2, net.now).position[1] == 7);
    net.samples[1].flags = 0;
    net.Run();
    CHECK(see(2, net.now).where == Where::away);  // in the menu
    net.samples[1].flags = Playing;
    net.Run();
    CHECK(see(3, net.now).where == Where::dead && see(2, net.now + kSceneSampleMs + 100).where == Where::away);
    CHECK(see(3, net.now).id == 3 && !see(3, net.now).present);  // dead
    CHECK(see(4, net.now).id == 4 && !see(4, net.now).present);  // elsewhere
    CHECK(see(2, net.now, false).id == 2 && !see(2, net.now, false).present);
    CHECK(see(2, net.now + kSceneSampleMs - 100).present && !see(2, net.now + kSceneSampleMs + 100).present);
    net.peers[0].Tick(net.now + kLostAfterMs + 100, false, net.samples[0]);
    CHECK(see(2, net.now + kLostAfterMs + 100).id == 2 && see(2, net.now + kLostAfterMs + 100).lost && see(2, net.now + kLostAfterMs + 100).where == Where::away);
}

static void FourPlayers() {
    Network net;
    net.Connect();
    for (int i = 0; i < 4; ++i) {
        net.samples[i].flags = Playing;
        net.samples[i].instance = i + 1;
        net.samples[i].position[0] = float(i * 100);
        strcpy(net.samples[i].area, "village");
    }
    net.Run();
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) if (i != j) {
        const auto* sample = net.peers[i].Find(j + 1)->peerSnapshot(net.now);
        CHECK(sample && sample->instance == unsigned(j + 1) && sample->position[0] == j * 100);
    }
    CHECK(!net.peers[0].Call(5, net.now));
    CHECK(!net.peers[0].Incoming(5, net.now));
    CHECK(net.peers[0].Call(2, net.now)->state() == State::connected);
    net.Run(true);
    for (int i = 1; i < 4; ++i) CHECK(net.peers[i].firing());
    CHECK(!net.peers[0].firing());
    net.Run(false);
    for (auto& p : net.peers) CHECK(!p.firing());
    for (int i = 0; i < 32; ++i) net.Run(false, 3);
    for (int i = 0; i < 3; ++i) CHECK(net.peers[i].connected() == 2);
    net.Run(); net.Run();
    for (auto& p : net.peers) CHECK(p.connected() == 3);
    net.peers[3].HangUp(net.now);
    net.Run();
    CHECK(net.peers[3].connected() == 0);
    for (int i = 0; i < 3; ++i) CHECK(net.peers[i].connected() == 2);
    CHECK(net.peers[0].Call(4, net.now));
    net.Run();
    CHECK(net.peers[3].Ringing());
    net.peers[3].Ringing()->Accept(net.now);
    net.Run(); net.Run();
    CHECK(net.peers[0].connected() == 3);
}

static void DismissAndReuse() {
    Peers p(Ignore, nullptr);
    p.Call(1, 1000);
    p.Incoming(2, 1000);
    p.Incoming(3, 1000);
    p.HangUp(1000);
    CHECK(p.Find(1)->state() == State::calling);
    CHECK(p.Ringing()->peer() == 3);
    CHECK(p.Incoming(4, 1100)); // rejected slot reused
    CHECK(!p.Incoming(2, 1200));
    p.HangUp(1300); // dismiss 4 (first slot), leaves 3
    CHECK(!p.Incoming(2, 1400)); // rejection survives reuse
    CHECK(p.Incoming(2, 1400 + kGiveUpAfterMs + 1));
    CHECK(!p.Call(0, 100000));
}

static void BadPackets() {
    Peers p(Ignore, nullptr);
    Packet packet{kMagic, kProtocol, Msg::state, 0, 0, 1, 1000, 0, 0, {}};
    p.Receive(1, &packet, sizeof packet, 1000);
    CHECK(!p.Find(1));
    packet.type = Msg::call;
    p.Receive(1, &packet, sizeof packet - 1, 1000);
    CHECK(!p.Find(1));
    packet.reserved = 1;
    p.Receive(1, &packet, sizeof packet, 1000);
    CHECK(!p.Find(1));
    packet.reserved = 0;
    p.Receive(1, &packet, sizeof packet, 1000);
    CHECK(p.Ringing());
    p.Ringing()->Accept(1000);
    packet.type = static_cast<Msg>(255);
    p.Receive(1, &packet, sizeof packet, 1000);
    CHECK(p.Find(1)->state() == State::calling);
    packet.type = Msg::state;
    p.Receive(1, &packet, sizeof packet, 1000);
    CHECK(p.connected() == 1);
}

static void Requests() {
    RequestQueue q;
    CHECK(!q.Push(0));
    for (int cycle = 0; cycle < 3; ++cycle) {
        for (uint64_t id = 1; id <= 16; ++id) CHECK(q.Push(id));
        CHECK(q.Push(8));
        CHECK(!q.Push(17));
        for (uint64_t id = 1; id <= 16; ++id) CHECK(q.Pop() == id);
        CHECK(q.Pop() == 0);
    }
}
int main() {
    FriendsForAScene();
    FourPlayers(); DismissAndReuse(); BadPackets(); Requests();
    printf("peers_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}
