#include <stdio.h>
#include <string.h>
#include "killlog.h"

using namespace coop;
static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static void Ignore(void*, uint64_t, const Packet&) {}
static void IgnoreKill(void*, uint64_t, const void*, size_t) {}

static void Dedup() {
    static KillLog log;
    log.Clear();
    CHECK(log.Add({5, 9}, false));
    CHECK(!log.Add({5, 9}, false));
    CHECK(!log.Add({5, 9}, true));
    CHECK(log.Add({5, 10}, false));  // same id in another area is a different kill
    CHECK(log.size() == 2);
}

static void Bound() {
    static KillLog log;
    log.Clear();
    for (uint32_t id = 1; id <= kKillMax + 1; ++id) CHECK(log.Add({id, 1}, false));
    CHECK(log.size() == kKillMax);
    CHECK(log.at(0).id == 2);
    CHECK(log.Add({1, 1}, false));  // the evicted one is unknown again
}

static void PendingAndMarks() {
    static KillLog log;
    log.Clear();
    log.Add({1, 7}, false);
    log.Add({2, 7}, false);
    log.Add({3, 8}, false);
    log.Add({4, 7}, true);
    KillRecord out[8];
    CHECK(log.Pending(7, out, 8) == 2 && out[0].id == 1 && out[1].id == 2);
    CHECK(log.Pending(8, out, 8) == 1 && out[0].id == 3);
    CHECK(log.Pending(9, out, 8) == 0);
    CHECK(log.Pending(7, out, 1) == 1);
    CHECK(log.Pending(7, out, 8, 1) == 1 && out[0].id == 2);
    CHECK(log.Pending(7, out, 8, 2) == 0);
    log.MarkApplied({1, 7});
    log.MarkFailed({2, 7});
    CHECK(log.Pending(7, out, 8) == 0);
    log.MarkApplied({3, 7});  // wrong area: no effect
    CHECK(log.Pending(8, out, 8) == 1);
}

static void Reopen() {
    static KillLog log;
    log.Clear();
    log.Add({1, 7}, false);
    log.Add({2, 7}, false);
    log.Add({3, 7}, true);
    log.MarkApplied({1, 7});
    log.MarkFailed({2, 7});
    KillRecord out[8];
    CHECK(log.Pending(7, out, 8) == 0);
    log.Reopen();
    CHECK(log.Pending(7, out, 8) == 1 && out[0].id == 1);
}

static void Wire() {
    KillRecord records[kKillPerMessage + 1];
    for (uint32_t i = 0; i < kKillPerMessage + 1; ++i) records[i] = {i + 1, 0x1234};
    KillMessage message;
    KillRecord out[kKillPerMessage];
    size_t count = 0;
    const size_t sizes[] = {1, kKillPerMessage};
    for (size_t n : sizes) {
        const size_t bytes = EncodeKills(records, n, message);
        CHECK(bytes == 8 + 8 * n);
        CHECK(DecodeKills(&message, bytes, out, &count) && count == n);
        CHECK(memcmp(out, records, n * sizeof(KillRecord)) == 0);
    }
    CHECK(EncodeKills(records, 0, message) == 0);
    CHECK(EncodeKills(records, kKillPerMessage + 1, message) == 0);

    const size_t bytes = EncodeKills(records, 2, message);
    CHECK(DecodeKills(&message, bytes, out, &count));
    CHECK(!DecodeKills(&message, bytes + 1, out, &count));
    CHECK(!DecodeKills(&message, bytes - 1, out, &count));
    CHECK(!DecodeKills(&message, 7, out, &count));
    CHECK(!DecodeKills(nullptr, bytes, out, &count));
    auto Mutated = [&](auto change) {
        KillMessage copy = message;
        change(copy);
        return DecodeKills(&copy, bytes, out, &count);
    };
    CHECK(!Mutated([](KillMessage& m) { m.count = 0; }));
    CHECK(!Mutated([](KillMessage& m) { m.count = 65; }));
    CHECK(!Mutated([](KillMessage& m) { m.count = 3; }));
    CHECK(!Mutated([](KillMessage& m) { m.magic ^= 1; }));
    CHECK(!Mutated([](KillMessage& m) { m.protocol = kProtocol - 1; }));
    CHECK(!Mutated([](KillMessage& m) { m.reserved = 1; }));
    CHECK(!Mutated([](KillMessage& m) { m.records[1].id = 0; }));
    CHECK(!Mutated([](KillMessage& m) { m.records[1].id = kPlacedIdLimit; }));
    CHECK(!Mutated([](KillMessage& m) { m.records[1].area = 0; }));
    CHECK(Mutated([](KillMessage& m) { m.records[1].id = kPlacedIdLimit - 1; }));
}

static void Hash() {
    CHECK(AreaHash("") == 0 && AreaHash(nullptr) == 0);
    CHECK(AreaHash("a") == 0xe40c292c);  // FNV-1a 32 reference value
    CHECK(AreaHash("village") != AreaHash("camp"));
}

// Four connected endpoints exchanging kill messages through a queue.
struct Envelope { uint64_t from, to; size_t size; unsigned char data[sizeof(KillMessage)]; };
struct Network;
struct Endpoint { Network* net; uint64_t id; };
static void SendPacket(void*, uint64_t, const Packet&);
static void SendKill(void*, uint64_t, const void*, size_t);
struct Network {
    Endpoint endpoints[4]{{this, 1}, {this, 2}, {this, 3}, {this, 4}};
    Peers peers[4]{{SendPacket, &endpoints[0]}, {SendPacket, &endpoints[1]},
                   {SendPacket, &endpoints[2]}, {SendPacket, &endpoints[3]}};
    KillNet nets[4]{{SendKill, &endpoints[0]}, {SendKill, &endpoints[1]},
                    {SendKill, &endpoints[2]}, {SendKill, &endpoints[3]}};
    struct Packed { uint64_t from, to; Packet packet; } packets[128]{};
    int packetCount = 0;
    Envelope queue[1024]{};
    int count = 0;
    uint32_t now = 1000;
    bool skipFanout = false;
    void Run() {
        now += 100;
        for (int i = 0; i < 4; ++i) peers[i].Tick(now, false);
        for (int i = 0; i < packetCount; ++i) {
            const auto& p = packets[i];
            if (p.to >= 1 && p.to <= 4) peers[p.to - 1].Receive(p.from, &p.packet, sizeof p.packet, now);
        }
        packetCount = 0;
        for (int i = 0; i < 4; ++i) nets[i].Tick(peers[i]);
    }
    void Deliver() {
        for (int i = 0; i < count; ++i) {
            const auto& e = queue[i];
            nets[e.to - 1].Receive(peers[e.to - 1], e.from, e.data, e.size);
        }
        count = 0;
    }
    void Connect() {
        for (int i = 0; i < 4; ++i)
            for (int j = i + 1; j < 4; ++j) peers[i].Call(j + 1, now);
        Run();
        for (auto& p : peers) while (auto* link = p.Ringing()) link->Accept(now);
        Run(); Run();
        for (auto& p : peers) CHECK(p.connected() == 3);
    }
};
static void SendPacket(void* ctx, uint64_t to, const Packet& packet) {
    auto& endpoint = *static_cast<Endpoint*>(ctx);
    auto& net = *endpoint.net;
    CHECK(net.packetCount < 128);
    if (net.packetCount < 128) net.packets[net.packetCount++] = {endpoint.id, to, packet};
}
static void SendKill(void* ctx, uint64_t to, const void* data, size_t size) {
    auto& endpoint = *static_cast<Endpoint*>(ctx);
    auto& net = *endpoint.net;
    if (net.skipFanout && to == 4) return;
    CHECK(net.count < 1024 && size <= sizeof(KillMessage));
    if (net.count < 1024 && size <= sizeof(KillMessage)) {
        auto& e = net.queue[net.count++];
        e.from = endpoint.id; e.to = to; e.size = size;
        memcpy(e.data, data, size);
    }
}

static Network net;
static bool Knows(int node, KillRecord r) {
    for (size_t i = 0; i < net.nets[node].log().size(); ++i)
        if (net.nets[node].log().at(i).id == r.id && net.nets[node].log().at(i).area == r.area) return true;
    return false;
}

static void FourPlayers() {
    net.Connect();
    net.Deliver();
    net.nets[0].Local(net.peers[0], {10, 1});
    net.Deliver();
    for (int i = 0; i < 4; ++i) CHECK(Knows(i, {10, 1}));
    KillRecord out[4];
    CHECK(net.nets[0].log().Pending(1, out, 4) == 0);  // the killer already applied it
    CHECK(net.nets[1].log().Pending(1, out, 4) == 1);

    // The same record arriving twice is added once.
    net.nets[0].Local(net.peers[0], {10, 1});
    net.Deliver();
    CHECK(net.nets[1].log().size() == 1);

    // Late joiner and chunking: more than one message worth of records.
    for (uint32_t id = 100; id < 100 + 150; ++id) net.nets[0].Local(net.peers[0], {id, 1});
    net.Deliver();
    CHECK(net.nets[1].log().size() == 151);
    net.peers[3].HangUp(net.now);
    net.Run();
    net.nets[3].log().Clear();
    CHECK(net.peers[0].connected() == 2);
    net.nets[0].Local(net.peers[0], {900, 1});
    net.Deliver();
    CHECK(!Knows(3, {900, 1}));
    CHECK(net.peers[0].Call(4, net.now));
    net.Run();
    net.peers[3].Ringing()->Accept(net.now);
    net.Run(); net.Run(); net.Run();
    CHECK(net.peers[0].connected() == 3);
    net.Deliver();
    CHECK(net.nets[3].log().size() == 152);
    CHECK(Knows(3, {10, 1}) && Knows(3, {900, 1}));
}

static void SkippedLink() {
    static Network second;
    second.Connect();
    second.skipFanout = true;
    second.nets[0].Local(second.peers[0], {7, 1});
    second.Deliver();
    CHECK(second.nets[1].log().size() == 1 && second.nets[2].log().size() == 1 && second.nets[3].log().size() == 0);
}

static void SenderFilter() {
    static Network three;
    three.Connect();
    KillRecord record{5, 1};
    KillMessage message;
    const size_t bytes = EncodeKills(&record, 1, message);
    CHECK(three.nets[0].Receive(three.peers[0], 2, &message, bytes) == 1);
    CHECK(three.nets[0].Receive(three.peers[0], 99, &message, bytes) == 0);
    KillRecord other{6, 1};
    const size_t bytes2 = EncodeKills(&other, 1, message);
    CHECK(three.nets[0].Receive(three.peers[0], 99, &message, bytes2) == 0);
    CHECK(three.nets[0].log().size() == 1);
}

// The set lives for the whole session: nothing clears it while no link is up.
static void KeepsSet() {
    Peers none(Ignore, nullptr);
    KillNet net2(IgnoreKill, nullptr);
    net2.log().Add({1, 1}, true);
    for (int i = 0; i < 10; ++i) net2.Tick(none);
    CHECK(net2.log().size() == 1);
}

// The reliable channel can beat the state packet that makes the link connected.
static void EarlyMessage() {
    Peers p(Ignore, nullptr);
    KillNet net2(IgnoreKill, nullptr);
    KillRecord record{5, 1};
    KillMessage message;
    const size_t bytes = EncodeKills(&record, 1, message);
    CHECK(net2.Receive(p, 10, &message, bytes) == 0);  // no link at all
    p.Call(10, 1000);
    CHECK(p.Find(10)->state() == State::calling);
    CHECK(net2.Receive(p, 10, &message, bytes) == 1);
    Packet call{kMagic, kProtocol, Msg::call, 0, 0, 1, 1000, 0, 0, {}};
    p.Receive(11, &call, sizeof call, 1000);
    CHECK(p.Find(11)->state() == State::ringing);
    KillRecord other{6, 1};
    const size_t bytes2 = EncodeKills(&other, 1, message);
    CHECK(net2.Receive(p, 11, &message, bytes2) == 0);  // an unanswered invitation is not trusted
}

// A link that reconnects under a different peer id gets the whole set again.
struct Counter { int sent = 0; uint64_t last = 0; };
static void CountKill(void* ctx, uint64_t to, const void*, size_t) {
    auto& c = *static_cast<Counter*>(ctx);
    ++c.sent; c.last = to;
}
static void Connect(Peers& p, uint64_t id, uint32_t now) {
    Packet packet{kMagic, kProtocol, Msg::call, 0, 0, 1, now, 0, 0, {}};
    p.Receive(id, &packet, sizeof packet, now);
    CHECK(p.Ringing());
    p.Ringing()->Accept(now);
    packet.type = Msg::state;
    p.Receive(id, &packet, sizeof packet, now);
}
static void NewPeerSameSlot() {
    Peers p(Ignore, nullptr);
    Counter counter;
    KillNet net2(CountKill, &counter);
    net2.log().Add({1, 1}, true);
    Connect(p, 10, 1000);
    CHECK(p.connected() == 1);
    net2.Tick(p);
    CHECK(counter.sent == 1 && counter.last == 10);
    net2.Tick(p);
    CHECK(counter.sent == 1);
    p.HangUp(1200);
    CHECK(p.connected() == 0);
    Connect(p, 11, 1300);
    CHECK(p.connected() == 1);
    net2.Tick(p);
    CHECK(counter.sent == 2 && counter.last == 11);
}

// A runtime-born id stays on this machine; it must not spoil the chunk it would share with placed ids.
static void RuntimeIdsStayLocal() {
    Peers p(Ignore, nullptr);
    Counter counter;
    KillNet net2(CountKill, &counter);
    Connect(p, 10, 1000);
    net2.Tick(p);
    net2.Local(p, {kPlacedIdLimit + 5, 1});
    CHECK(counter.sent == 0);
    net2.Local(p, {7, 1});
    CHECK(counter.sent == 1);
    CHECK(net2.log().size() == 2);
    Peers q(Ignore, nullptr);
    Counter again;
    KillNet net3(CountKill, &again);
    net3.log().Add({kPlacedIdLimit + 9, 1}, true);
    net3.log().Add({8, 1}, true);
    Connect(q, 11, 1000);
    net3.Tick(q);
    CHECK(again.sent == 1);
}

int main() {
    Dedup(); Bound(); PendingAndMarks(); Reopen(); Wire(); Hash();
    FourPlayers(); SkippedLink(); SenderFilter(); KeepsSet(); EarlyMessage(); NewPeerSameSlot(); RuntimeIdsStayLocal();
    printf("killlog_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}
