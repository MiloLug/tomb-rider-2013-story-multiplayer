#pragma once
#include <stddef.h>
#include <stdint.h>

// What was seen of a scene, by its frames: named numbers and when they changed. Pure.
namespace track {

struct Fact { uint64_t key, value; };

// The upper byte of a key is its kind.
constexpr uint64_t Key(uint8_t kind, uint32_t id, uint32_t sub) { return uint64_t(kind) << 56 | uint64_t(id) << 16 | (sub & 0xffff); }

class Track {
public:
    static constexpr size_t kKeys = 1024, kChanges = 24000;
    void Clear() { keys_ = changes_ = 0; first_ = last_ = -1; full_ = false; }
    // All facts at this frame; one that was there before and is not listed is gone. Frames only grow.
    void Add(int frame, const Fact* facts, size_t count) {
        if (first_ < 0) first_ = frame;
        last_ = frame;
        ++round_;
        for (size_t i = 0; i < count; ++i) Put(frame, facts[i].key, facts[i].value, true);
        for (size_t k = 0; k < keys_; ++k) if (key_[k].round != round_ && change_[key_[k].last].there) Change(frame, k, 0, false);
    }
    bool full() const { return full_; }
    int first() const { return first_; }
    int last() const { return last_; }
    size_t keys() const { return keys_; }
    size_t changes() const { return changes_; }
    uint64_t key(size_t index) const { return key_[index].key; }
    // Whether the fact was so at any frame from..to. within: how far the value may be off.
    bool Was(uint64_t key, bool there, uint64_t value, int from, int to, uint64_t within = 0) const {
        const int k = Find(key);
        if (k < 0) return !there;
        if (from < first_) from = first_;
        if (key_[k].from > first_ && from < key_[k].from && !there) return true;
        for (int c = int(key_[k].begin); c >= 0; c = change_[c].next) {
            const auto& now = change_[c];
            const int end = now.next < 0 ? INT32_MAX : change_[now.next].frame - 1;
            if (now.frame > to || end < from) continue;
            if (now.there == there && (!there || Off(now.value, value) <= within)) return true;
        }
        return false;
    }
    // The value at a frame, for the report. False when it was not there.
    bool At(uint64_t key, int frame, uint64_t* value) const {
        const int k = Find(key);
        bool there = false;
        for (int c = k < 0 ? -1 : int(key_[k].begin); c >= 0 && change_[c].frame <= frame; c = change_[c].next) { there = change_[c].there; *value = change_[c].value; }
        return there;
    }

private:
    struct KeyRow { uint64_t key; uint32_t begin, last, round; int from; };
    struct ChangeRow { uint64_t value; int frame, next; bool there; };
    static uint64_t Off(uint64_t a, uint64_t b) { return a > b ? a - b : b - a; }
    int Find(uint64_t key) const {
        for (size_t k = 0; k < keys_; ++k) if (key_[k].key == key) return int(k);
        return -1;
    }
    void Put(int frame, uint64_t key, uint64_t value, bool there) {
        int k = Find(key);
        if (k < 0) {
            if (keys_ == kKeys || changes_ == kChanges) { full_ = true; return; }
            k = int(keys_++);
            key_[k] = {key, uint32_t(changes_), uint32_t(changes_), round_, frame};
            change_[changes_++] = {value, frame, -1, there};
            return;
        }
        key_[k].round = round_;
        const ChangeRow& last = change_[key_[k].last];
        if (last.there != there || last.value != value) Change(frame, size_t(k), value, there);
    }
    void Change(int frame, size_t k, uint64_t value, bool there) {
        if (changes_ == kChanges) { full_ = true; return; }
        change_[key_[k].last].next = int(changes_);
        key_[k].last = uint32_t(changes_);
        change_[changes_++] = {value, frame, -1, there};
    }

    KeyRow key_[kKeys];
    ChangeRow change_[kChanges];
    size_t keys_ = 0, changes_ = 0;
    uint32_t round_ = 0;
    int first_ = -1, last_ = -1;
    bool full_ = false;
};

// Compares what is seen now with a track, frame by frame.
class Judge {
public:
    struct Fault { uint64_t key; int frame; bool there; uint64_t value; };
    static constexpr size_t kFaults = 64;
    void Clear() { rows_ = faults_ = seen_ = 0; }
    // reach: frames the two may be apart. patience(key): ms a difference may last, ~0u for ever. within(kind): see Track::Was.
    template<class Patience, class Near> void Step(const Track& track, uint32_t now, int frame, int reach, const Fact* facts, size_t count, Patience patience, Near within) {
        if (frame < track.first() || frame > track.last()) return;
        ++seen_;
        const auto look = [&](uint64_t key, bool there, uint64_t value) {
            const uint8_t kind = uint8_t(key >> 56);
            const bool good = track.Was(key, there, value, frame - reach, frame + reach, within(kind));
            size_t r = 0;
            while (r < rows_ && row_[r].key != key) ++r;
            if (good) { if (r < rows_ && !row_[r].told) row_[r] = row_[--rows_]; return; }
            if (r == rows_) { if (rows_ == sizeof row_ / sizeof *row_) return; row_[rows_++] = {key, now, false}; }
            if (row_[r].told || now - row_[r].since < patience(key)) return;
            row_[r].told = true;
            if (faults_ < kFaults) fault_[faults_] = {key, frame, there, value};
            ++faults_;
        };
        for (size_t i = 0; i < count; ++i) look(facts[i].key, true, facts[i].value);
        for (size_t k = 0; k < track.keys(); ++k) {
            bool here = false;
            for (size_t i = 0; i < count && !here; ++i) here = facts[i].key == track.key(k);
            if (!here) look(track.key(k), false, 0);
        }
    }
    size_t faults() const { return faults_; }  // also those there was no room for
    const Fault& fault(size_t index) const { return fault_[index]; }
    size_t seen() const { return seen_; }      // frames compared

private:
    struct Row { uint64_t key; uint32_t since; bool told; } row_[Track::kKeys];
    Fault fault_[kFaults];
    size_t rows_ = 0, faults_ = 0, seen_ = 0;
};

}  // namespace track
