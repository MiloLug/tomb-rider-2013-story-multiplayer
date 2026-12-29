#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

// Which costume a friend's model wears here. Costumes go by the number of the object that holds the mesh.
namespace costume {

constexpr uint32_t kRoomMb = 400;          // of address space, or a friend's costume is not loaded
constexpr uint32_t kStandardRoomMb = 200;
constexpr uint32_t kLargestMb = 106;       // costume, unpacked
constexpr uint32_t kUnknownMs = 3000;      // until a friend whose costume was not told gets the standard one
constexpr uint32_t kLoadMs = 10000, kKeepMs = 10000;

// A value of dirt or blood on the skin as it is sent.
inline uint8_t SkinByte(float value) { return uint8_t(fminf(fmaxf(value, 0.f), 1.f) * 255.f + .5f); }

struct Option {
    uint32_t object;  // 0: there is none
    bool held;        // this game loads it for a friend already, or has it loaded
};
struct Options {
    Option friends;   // 0 also when it is not known here, or not owned
    Option standard;
    uint32_t own;     // what the local Lara wears; always loaded
    uint32_t freeMb;
};
// Whether the free space decides anything: finding it out takes time.
inline bool NeedsRoom(const Options& o) {
    const Option& first = o.friends.object ? o.friends : o.standard;
    return first.object && !first.held && first.object != o.own;
}
inline uint32_t Choose(const Options& o) {
    if (o.friends.object && (o.friends.held || o.friends.object == o.own || o.freeMb >= kRoomMb)) return o.friends.object;
    if (o.standard.object && (o.standard.held || o.standard.object == o.own || o.freeMb >= kStandardRoomMb)) return o.standard.object;
    return o.own;
}

// Counted loads of costumes, one per object however many friends wear it.
class Wardrobe {
public:
    struct Entry { uint32_t object, since, wantedAt; bool ready, failed; };
    // Marks the object as wanted now. True when it has to be loaded.
    bool Want(uint32_t object, uint32_t now) {
        if (Entry* e = Find(object)) { e->wantedAt = now; return false; }
        if (count_ == kMax) return false;
        entries_[count_++] = {object, now, now, false, false};
        return true;
    }
    void Loaded(uint32_t object, bool loaded, uint32_t now) {
        Entry* e = Find(object);
        if (!e) return;
        e->ready = loaded;
        if (loaded) { e->since = now; e->failed = false; }
        else if (now - e->since >= kLoadMs) e->failed = true;
    }
    // An object nobody wanted for that long, taken out; 0 when there is none. One that failed stays, or it would be tried for ever.
    uint32_t TakeUnwanted(uint32_t now, uint32_t keepMs = kKeepMs) {
        for (size_t i = 0; i < count_; ++i) {
            if (entries_[i].failed || now - entries_[i].wantedAt < keepMs) continue;
            const uint32_t object = entries_[i].object;
            entries_[i] = entries_[--count_];
            return object;
        }
        return 0;
    }
    bool Holds(uint32_t object) const { return const_cast<Wardrobe*>(this)->Find(object); }
    bool Ready(uint32_t object) const { const Entry* e = const_cast<Wardrobe*>(this)->Find(object); return e && e->ready; }
    bool Failed(uint32_t object) const { const Entry* e = const_cast<Wardrobe*>(this)->Find(object); return e && e->failed; }
    uint32_t Pending() const {  // loads still running
        uint32_t count = 0;
        for (size_t i = 0; i < count_; ++i) count += !entries_[i].ready && !entries_[i].failed;
        return count;
    }
    size_t size() const { return count_; }
    const Entry& at(size_t i) const { return entries_[i]; }

private:
    static constexpr size_t kMax = 48;  // more than Lara has costumes, and all that can hang on three friends
    Entry* Find(uint32_t object) {
        for (size_t i = 0; i < count_; ++i) if (entries_[i].object == object) return &entries_[i];
        return nullptr;
    }
    Entry entries_[kMax]{};
    size_t count_ = 0;
};

}  // namespace costume
