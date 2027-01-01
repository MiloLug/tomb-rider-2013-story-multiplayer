#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/peers.h"

// Shared world state: which machine decides the NPCs of an area, how others pair with them, and the wire format.
// No Windows calls and no engine access.
namespace coop {

constexpr uint32_t kNpcMagic = 0x4e435254, kEventMagic = 0x45435254;
constexpr size_t kNpcPerPart = 24, kNpcParts = 5, kNpcMax = kNpcPerPart * kNpcParts;
constexpr size_t kInputMax = 32, kLookMax = 32, kSkinBones = 256, kGearMax = 16, kSwapMax = 32, kUnitMax = 16;
constexpr uint32_t kListEveryMs = 100, kClaimLostMs = 3000, kClaimWaitMs = 1000, kUnpairedMs = 5000;
constexpr float kPairRange = 3000.f;
// Beyond this the level around the spot may not be loaded, so nothing is created there.
constexpr float kBirthRange = 5000.f;
constexpr uint32_t kHurtSettleMs = 2000, kUnlistedMs = 1000, kBirthRetryMs = 10000, kTogetherMs = 30000;
constexpr uint32_t kSameOfferMs = 2000, kFirstListMs = 2000, kTellAgainMs = 3000;
constexpr uint32_t kSameBodyMs = 5000;
constexpr float kSameBodyRange = 600.f;
constexpr int kBirthTries = 3;
constexpr size_t kOpenMax = 8, kDeathMax = 512, kHitMax = 96, kMarks = kMaxPeers + 1;
constexpr uint32_t kSureAliveMs = kUnpairedMs + 1000;

// FNV-1a 32; 0 means unknown and is never returned for a non-empty name.
uint32_t AreaHash(const char* area);
// Distinct per Steam account; fits the 32-bit fields of the wire format.
inline uint32_t Account(uint64_t steamId) { return uint32_t(steamId); }

struct NpcEntry {
    uint32_t id;      // the sender's instance id
    uint32_t object;  // object type, equal on every machine
    float position[3];
    float yaw;
    int32_t hp;
    uint32_t flags;       // instance flags
    uint32_t originId;    // set on a copy made for another machine's offer: that machine's id
    uint32_t originPeer;  // and its account
};
constexpr uint32_t kNpcSceneActor = 0x10;  // of the flags: a running scene moves it, and may take it away at its end
// Every game numbers its hits. The health in a list contains those of this account up to this number; account 0: unused.
struct HitMark { uint32_t account, number; };
enum class NpcKind : uint8_t { list = 1, offer = 2 };
struct NpcMessage {
    uint32_t magic;
    uint8_t protocol;
    NpcKind kind;
    uint8_t part, parts;
    uint32_t count;  // entries in this part
    uint32_t area;
    uint32_t sequence;
    HitMark marks[kMarks];
    NpcEntry entries[kNpcPerPart];
};
constexpr size_t kNpcHeader = 20 + 8 * kMarks;
static_assert(sizeof(NpcEntry) == 40 && sizeof(NpcMessage) == kNpcHeader + 40 * kNpcPerPart, "wire size; bump kProtocol on change");

// Bytes written to out, 0 on invalid arguments.
size_t EncodeNpcs(NpcKind kind, uint32_t area, uint32_t sequence, int part, int parts, const NpcEntry* entries, size_t count,
                  const HitMark* marks, NpcMessage& out);  // marks: kMarks of them, or nullptr
bool DecodeNpcs(const void* data, size_t size, NpcMessage& out);

enum class EventType : uint8_t { damage = 1, death, item, trait, scene, input, struggle, reloaded, looks, alive, costume, gear, swaps, pieces, picture, skin, nodes, props, gift, things, places, ropes, pose, crowd, parts, figure, links, ask };
enum class ScenePhase : uint32_t { request = 1, cancel, start, playing, ended, actorDied, behind };
struct DamageEvent { uint32_t id; int32_t amount; uint32_t killed, number; };  // id: the deciding game's; number: see HitMark
struct AliveEvent { uint32_t id; };  // the deciding game's id; the same enemy lives in the sender's game
// again: a death already on record was repeated in the deciding game after a reload, so it makes no new record.
// open: not dead in the sender's own game, which only heard of it or went back to an earlier save. age: ms since it happened.
struct DeathEvent { uint32_t id, object; float position[3]; uint32_t area, again, age, open; };
struct ItemEvent { uint32_t object, type; };
struct TraitEvent { uint32_t id; };
// Level pieces ("stream layers") of one unit that are switched on; bit = layer + 1. Layer -1 is what stands in
// no piece; scripts switch it off for a neighbouring unit.
struct LayerSet {
    uint32_t bits[4];
    bool Has(int layer) const { return (bits[uint32_t(layer + 1) / 32] >> (uint32_t(layer + 1) % 32) & 1) != 0; }
    void Set(int layer, bool on) {
        const uint32_t bit = 1u << (uint32_t(layer + 1) % 32);
        uint32_t& word = bits[uint32_t(layer + 1) / 32];
        word = on ? word | bit : word & ~bit;
    }
};
constexpr int kLayerMax = 127;
// locked: the level's script keeps the sender from walking. actor: who acts, 0: the sender. With `ended`, not 0: only an
// answer to a request, and the sender's present scene goes on.
struct SceneEvent { uint32_t unit, cine; ScenePhase phase; float position[3]; uint32_t locked, reserved; uint64_t actor; };
// The level pieces in all units loaded in the sender's game, at this frame of the scene; frame 0: as it begins.
struct UnitPieces { uint32_t unit; LayerSet layers; };
struct PiecesEvent { uint32_t unit, cine, count, frame; UnitPieces units[kUnitMax]; };
// down: bit 0 held in the game controller, bit 1 requested on the device
struct InputEntry { uint16_t action; uint16_t down; float analog; float direction[3]; };
struct InputEvent { uint32_t count; InputEntry entries[kInputMax]; };
struct StruggleEvent { float meter; uint32_t state; };
// age: ms since the reload, when it is told again to a friend who was not connected.
// dropAge: 0, or the sender forgot the deaths of the area from dropAge to age ms ago, and nobody else is there.
struct ReloadedEvent { uint32_t area, dropAge, age; };
// The look of a scene's actor in the acting player's game. hidden: bit per draw group of the mesh; the bits mean the same
// only on the same model of the same object.
// skin: only valid with evenSkin, all bones alike. For Lara (kLaraLook) object is her costume's; her skin is in CostumeEvent.
// coloured: the game gave the actor's clothes colours by chance, 1/4096 each; else they are 0.
struct LookEntry { uint32_t id; uint16_t object, model; uint64_t hidden; uint8_t skin[2], evenSkin, coloured, reserved[4]; uint16_t colours[4][3]; };
constexpr uint32_t kLaraLook = INT32_MAX;
// sceneVersion: the sender's Lara wears the version of her costume for scenes.
struct LooksEvent { uint32_t unit, cine; uint16_t count, sceneVersion; uint32_t frame; LookEntry entries[kLookMax]; };
// Materials scripts have put in place of a mesh's own, by resource id, equal on every machine. count 0: none any more.
struct SwapEntry { uint32_t id, from, to; };
struct SwapsEvent { uint32_t unit, cine, count, frame; SwapEntry entries[kSwapMax]; };
// What the sender's Lara wears in play, also while a script has her in the version of it for scenes.
// object: holds the mesh, equal on every machine, unlike the number of the outfit. state: how worn it is.
// hidden: see LookEntry. skin: dirt, blood and water per bone, in two layers. unit, cine, frame: of the scene she acts in, unit 0: none.
struct CostumeEvent { uint32_t object, state; uint64_t hidden; uint16_t unit, cine; uint32_t frame; uint8_t skin[kSkinBones][2]; };
bool SameList(const CostumeEvent& a, const CostumeEvent& b);  // but for the frame
// A thing that hangs on the sender's Lara: a weapon, a tool, her hair. object, model, hidden: see LookEntry.
// on: 0 for herself, else the number, from 1, of the earlier entry it hangs on, as an arrow on the bow.
// nth: of the same object in the sender's list, from 0.
// at: where on that, by: where on the thing. A link of kind bone goes by index, of kind marker by number or by place in the model's list.
// unit, cine, frame: as in CostumeEvent. actor: of that scene, when it hangs on one instead of on Lara; without hair.
enum class LinkKind : uint8_t { bone, marker, markerPlace };
struct GearEntry { uint64_t hidden; uint16_t object, at, by; uint8_t model; LinkKind atKind, byKind; uint8_t on, nth, reserved[5]; };
struct GearEvent { uint32_t count; uint16_t unit, cine; uint32_t frame, actor; GearEntry entries[kGearMax]; };
bool SameList(const GearEvent& a, const GearEvent& b);  // but for the frame
// Dirt and blood of a scene's actor per bone, when they differ from bone to bone. Bones mean the same only on the same object.
struct SkinEvent { uint32_t unit, cine, id; uint16_t object, bones; uint8_t skin[kSkinBones][2]; };
// How the sender's picture differs from the game's own: colour, blur, fog and the like. The engine keeps one block of values
// per kind and priority; the block goes by its resource id, equal on every machine.
constexpr size_t kPictureKinds = 13, kPicturePriorities = 4, kPictureMax = kPictureKinds * kPicturePriorities;
constexpr uint8_t kPictureFocus = 2;  // the kind that can follow somebody
constexpr uint32_t kPictureFadeMs = 60000, kEaseMax = 4, kFrameMax = 1000000;
// strength: where the fade ends, from: where it is now, of 255. A block that was taken off goes on with strength 0 until its fade is over.
struct PictureEntry { uint32_t block; float strength; uint16_t fadeMs; uint8_t kind, priority, ease, from, reserved[2]; };
struct PictureTarget { uint32_t id, bone; };  // id 0: none; kLaraLook: Lara
// Looks of simulated hair, such as wet: a number in Lara's data and one, equal on every machine.
constexpr uint32_t kDefaultHair = 0, kHairMax = 64;
// All of it at this frame of the scene; what is not listed is off. hair: its look. focus: per priority, whom that kind follows.
struct PictureEvent { uint32_t unit, cine, count, frame, hair; PictureTarget focus[kPicturePriorities]; PictureEntry entries[kPictureMax]; };
// A node of a level script, by the script's place in the level, equal on every machine. owner: the level unit or the placed object.
// print: a checksum of the kinds of all nodes of its script; one owner can have several scripts of the same length.
struct NodeKey { uint32_t owner; uint16_t flags, nodes, index, print; };
// What a node has done to an actor of the scene and is still to be seen or heard there: effects, or another mesh.
// nth: how often it has since the scene began, 0: before. ageMs: since it did. uses: which of the four that follow the node was given.
enum class NodeKind : uint8_t { effect = 1, mesh };
constexpr uint8_t kUsesPlace = 1, kUsesTurn = 2, kUsesTarget = 4, kUsesMarker = 8;
struct NodePlay { NodeKey node; uint32_t id; uint16_t nth, ageMs; int16_t marker; NodeKind kind; uint8_t uses; float place[3], turn[3], target[3]; };
constexpr size_t kPlayMax = 16;
constexpr float kPlayFar = 1000000.f;
// All of it at this frame of the scene; what is not listed any more is over.
struct NodesEvent { uint32_t unit, cine, count, frame; NodePlay plays[kPlayMax]; };
// What Lara holds in a scene and the scene takes from her things. thing: the scene's number for it, 0 to 6: radio, axe,
// torch, machine gun, shotgun, pistol, bow.
struct PropEntry { uint64_t hidden; uint16_t object; uint8_t model, thing, reserved[4]; };
constexpr size_t kPropMax = 7;
struct PropsEvent { uint32_t unit, cine, count, reserved; PropEntry entries[kPropMax]; };
// The script node that asked for a held scene. play all 0: it has no key that another game could find.
struct AskEvent { uint32_t unit, cine; NodeKey play; };
// Experience that the acting player's script gave for a scene. The node of an objective is told by the objective instead:
// owner is its number, flags kObjectiveFlags, the rest 0.
constexpr uint16_t kObjectiveFlags = 0xffff;
constexpr uint32_t kGiftMost = 100000;
struct GiftEvent { uint32_t unit, cine; NodeKey node; uint32_t amount; };
// What the sender sees of the level itself: a bit per placed object of each loaded unit, then one per group of its ground, both in
// the order of the level's file. Every unit begins a new word. People and the scene's actors are left to other messages.
constexpr size_t kThingWords = 256;
struct UnitThings { uint16_t unit, placed, groups, reserved; };
constexpr uint32_t ThingWords(const UnitThings& u) { return (u.placed + 31u) / 32 + (u.groups + 31u) / 32; }
struct ThingsEvent { uint32_t unit, cine, count, frame; UnitThings units[kUnitMax]; uint32_t seen[kThingWords]; };
uint32_t WordsOf(const ThingsEvent& things);  // of `seen` that are used
// Placed objects that are elsewhere than the level's file puts them.
// roams 1: it goes where it likes, as a bird does; every game keeps its own. 2: it swings far on its place; its pose is not told on.
struct ThingPlace { uint32_t id; float at[3], turn[3]; uint32_t roams; };
constexpr size_t kPlaceMax = 96;
struct PlacesEvent { uint32_t unit, cine, count, frame; ThingPlace places[kPlaceMax]; };
// The draw groups their meshes hide, for those that hide any. Each game draws lots for them, so hundreds do, with few masks.
// things: the id, and in the upper bits which of the masks. more: there were others that did not fit.
constexpr size_t kPartsMax = 448, kPartsMasks = 64;
constexpr uint32_t kPartsIdBits = 24;
struct PartsEvent { uint32_t unit, cine; uint16_t count, more; uint32_t frame, masks[kPartsMasks][2], things[kPartsMax]; };
void Hides(PartsEvent& parts, uint32_t id, uint64_t hidden);         // adds one
bool HiddenOf(const PartsEvent& parts, uint32_t id, uint64_t& hidden);  // false when that is not known
// How one of them holds its joints, each like animation::Bone, from where the level's file puts the thing.
struct JointPlace { int16_t values[12]; };
// How things sit on the bones of the scene's actors they hang on, where the engine keeps that from the moment of hanging.
// holder: the actor, as the scene numbers them. at, by, kinds: as in GearEntry; by 0xffff: its own middle.
struct HungThing { uint32_t id, holder; uint16_t at, by; LinkKind atKind, byKind; uint8_t reserved[2]; JointPlace place; };
constexpr size_t kLinkMax = 96;
struct LinksEvent { uint32_t unit, cine, count, frame; HungThing things[kLinkMax]; };
constexpr size_t kJointMax = 40;
struct PoseEvent { uint32_t unit, cine, id, frame, count; JointPlace joints[kJointMax]; };
// The same event tells how a thing that hangs on somebody holds its joints, each from where its first one is: a pistol in its holster.
// unit, cine and frame are 0 then. actor: 0 for Lara. nth: of the same object on the same body, from 0. 0: cannot be told.
constexpr uint32_t kGearPose = 0x40000000;
constexpr uint32_t GearPoseId(uint32_t actor, uint32_t object, uint32_t nth) { return actor < 1u << 17 && object < 1u << 12 && nth < 2 ? kGearPose | nth << 29 | actor << 12 | object : 0; }
// The ropes and cables the sender's level shows. They are drawn from one point to another and are part of no object.
// material: its resource id. length: of one turn of its texture.
struct RopeEntry { float from[3], to[3], thick, length; uint32_t material; };
constexpr size_t kRopeMax = 64;
struct RopesEvent { uint32_t unit, cine, count, frame; RopeEntry ropes[kRopeMax]; };
// The people and animals beside the actors that the acting player sees.
// at: in steps of 4 units. tooMany: there were more than fit, and the list is empty.
constexpr size_t kCrowdMax = 64, kCrowdHeader = 16;
struct CrowdOne { uint16_t object, dead; int16_t at[3]; };
struct CrowdEvent { uint32_t unit, cine; uint16_t count, tooMany; uint32_t frame; CrowdOne people[kCrowdMax]; };
// One of them, near and in view, as the acting player sees him: 40 bones a message, like animation::Bone, from root.
// id: of the instance in the sender's game. bones 0: he is not told of any longer. hidden: draw groups.
constexpr int kFigureParts = 7;
constexpr size_t kFigureHeader = 68;
struct FigureEvent {
    uint32_t unit, cine, frame, id;
    uint16_t object, bones;
    uint8_t model, part, dead, coloured;  // coloured: as of a LookEntry
    uint32_t hidden[2];
    uint16_t colours[4][3];
    float root[3];
    JointPlace joints[kJointMax];
};
constexpr int FigureParts(uint32_t bones) { return bones ? int((bones + kJointMax - 1) / kJointMax) : 1; }
constexpr uint32_t JointsIn(const FigureEvent& f) { return f.part * kJointMax >= f.bones ? 0 : f.bones - f.part * kJointMax < kJointMax ? f.bones - f.part * uint32_t(kJointMax) : uint32_t(kJointMax); }
struct EventMessage {
    uint32_t magic;
    uint8_t protocol;
    EventType type;
    uint16_t reserved;
    union {
        DamageEvent damage;
        DeathEvent death;
        ItemEvent item;
        TraitEvent trait;
        SceneEvent scene;
        InputEvent input;
        StruggleEvent struggle;
        ReloadedEvent reloaded;
        LooksEvent looks;
        AliveEvent alive;
        CostumeEvent costume;
        GearEvent gear;
        SwapsEvent swaps;
        PiecesEvent pieces;
        PictureEvent picture;
        SkinEvent skin;
        NodesEvent nodes;
        PropsEvent props;
        GiftEvent gift;
        ThingsEvent things;
        PlacesEvent places;
        RopesEvent ropes;
        CrowdEvent crowd;
        PoseEvent pose;
        PartsEvent parts;
        FigureEvent figure;
        LinksEvent links;
        AskEvent ask;
    };
};
constexpr size_t kEventHeader = 8;
constexpr size_t kLooksHeader = 16, kGearHeader = 16, kSwapsHeader = 16, kPiecesHeader = 16, kPictureHeader = 52, kSkinHeader = 16, kNodesHeader = 16, kPropsHeader = 16, kThingsHeader = 16 + 8 * kUnitMax, kPlacesHeader = 16, kPartsHeader = 16 + 8 * kPartsMasks, kRopesHeader = 16, kLinksHeader = 16, kPoseHeader = 20;
static_assert(sizeof(SceneEvent) == 40 && sizeof(AskEvent) == 20, "wire size; bump kProtocol on change");
static_assert(sizeof(CostumeEvent) == 24 + 2 * kSkinBones, "wire size; bump kProtocol on change");
static_assert(sizeof(GearEntry) == 24 && sizeof(GearEvent) == kGearHeader + 24 * kGearMax, "wire size; bump kProtocol on change");
static_assert(sizeof(LookEntry) == 48 && sizeof(LooksEvent) == kLooksHeader + 48 * kLookMax, "wire size; bump kProtocol on change");
static_assert(sizeof(SwapEntry) == 12 && sizeof(SwapsEvent) == kSwapsHeader + 12 * kSwapMax, "wire size; bump kProtocol on change");
static_assert(sizeof(UnitPieces) == 20 && sizeof(PiecesEvent) == kPiecesHeader + 20 * kUnitMax, "wire size; bump kProtocol on change");
static_assert(sizeof(PictureEntry) == 16 && sizeof(PictureEvent) == kPictureHeader + 16 * kPictureMax, "wire size; bump kProtocol on change");
static_assert(sizeof(SkinEvent) == kSkinHeader + 2 * kSkinBones, "wire size; bump kProtocol on change");
static_assert(sizeof(PropEntry) == 16 && sizeof(PropsEvent) == kPropsHeader + 16 * kPropMax, "wire size; bump kProtocol on change");
static_assert(sizeof(GiftEvent) == 24, "wire size; bump kProtocol on change");
static_assert(sizeof(NodePlay) == 60 && sizeof(NodesEvent) == kNodesHeader + 60 * kPlayMax, "wire size; bump kProtocol on change");
static_assert(sizeof(ThingsEvent) == kThingsHeader + 4 * kThingWords, "wire size; bump kProtocol on change");
static_assert(sizeof(ThingPlace) == 32 && sizeof(PlacesEvent) == kPlacesHeader + 32 * kPlaceMax, "wire size; bump kProtocol on change");
static_assert(sizeof(HungThing) == 40 && sizeof(LinksEvent) == kLinksHeader + 40 * kLinkMax, "wire size; bump kProtocol on change");
static_assert(sizeof(PartsEvent) == kPartsHeader + 4 * kPartsMax, "wire size; bump kProtocol on change");
static_assert(sizeof(RopeEntry) == 36 && sizeof(RopesEvent) == kRopesHeader + 36 * kRopeMax, "wire size; bump kProtocol on change");
static_assert(sizeof(CrowdOne) == 10 && sizeof(CrowdEvent) == kCrowdHeader + 10 * kCrowdMax, "wire size; bump kProtocol on change");
static_assert(sizeof(FigureEvent) == kFigureHeader + 24 * kJointMax && kFigureParts * kJointMax >= kSkinBones, "wire size; bump kProtocol on change");
static_assert(sizeof(JointPlace) == 24 && sizeof(PoseEvent) == kPoseHeader + 24 * kJointMax, "wire size; bump kProtocol on change");
constexpr uint32_t kActionCount = 532, kTraitCount = 256, kStruggleStates = 11, kCostumeStates = 16;
constexpr uint32_t kCostumeEveryMs = 500, kCostumeSceneMs = 100, kGearEveryMs = 100, kSkinEveryMs = 500;

// Size of the message on the wire for its type, 0 for an unknown one.
size_t EventSize(const EventMessage& message);
// Fills in the header; the caller sets type and payload.
size_t EncodeEvent(EventMessage& message);
bool DecodeEvent(const void* data, size_t size, EventMessage& out);

// Story items every player should own: weapons, climbing gear and fire tools.
bool SharedItemType(uint32_t type);

// Collects the parts of one sender's list; an incomplete list is never returned.
class NpcAssembler {
public:
    // True when message completed a list newer than the last one; read it with entries() and count().
    bool Receive(const NpcMessage& message, uint32_t now);
    const NpcEntry* entries() const { return done_; }
    size_t count() const { return doneCount_; }
    const HitMark* marks() const { return marks_; }
    uint32_t area() const { return area_; }
    void Reset() { *this = {}; }

private:
    NpcEntry parts_[kNpcParts][kNpcPerPart]{}, done_[kNpcMax]{};
    HitMark marks_[kMarks]{};
    uint8_t counts_[kNpcParts]{};
    uint32_t have_ = 0, sequence_ = 0, area_ = 0, doneSequence_ = 0, heardAt_ = 0;
    size_t doneCount_ = 0;
    int expected_ = 0;
    bool any_ = false;
};

// Which machine decides the NPCs of the local player's area.
class AreaClaim {
public:
    explicit AreaClaim(uint64_t self = 0) : self_(self) {}
    void SetSelf(uint64_t self) { self_ = self; }
    // area 0: loading or no level. paused: gives way to whoever claims the area meanwhile. Call every tick.
    void Update(uint32_t now, uint32_t area, bool paused = false);
    // A complete list of another machine, which is also its claim.
    void Heard(uint64_t peer, uint32_t area, uint32_t now);
    void Forget(uint64_t peer);
    // A checkpoint reload: the claim is given up and the wait starts again.
    void Reload(uint32_t now);
    uint32_t area() const { return area_; }
    uint64_t decider() const { return decider_; }  // 0 while waiting
    bool deciding() const { return decider_ && decider_ == self_; }

private:
    struct Claim { uint64_t peer; uint32_t area, at; } claims_[kMaxPeers]{};
    uint64_t self_, decider_ = 0;
    uint32_t area_ = 0, enteredAt_ = 0, other_ = 0, otherSince_ = 0, playedAt_ = 0;  // playedAt_: last tick without a pause
};

struct LocalNpc {
    uint32_t id, object;
    float position[3];
    float yaw;
    int32_t hp;
    uint32_t flags;
};

// Notices once that play stopped for longer than a failed read or two: a load, a reload or the menu.
// A long frame, or a game slowed down in the background, is no gap: only samples without play count.
class PlayGap {
public:
    bool Left(bool playing, uint32_t now) {
        if (!playing && !away_) { away_ = true; awayAt_ = now; }
        const bool left = started_ && away_ && !told_ && now - awayAt_ > 300;
        told_ |= left;
        if (playing) { started_ = true; away_ = told_ = false; }
        return left;
    }

private:
    uint32_t awayAt_ = 0;
    bool started_ = false, away_ = false, told_ = false;
};

// Deaths of the session, so a new deciding game and a reloaded player agree on who is dead.
class DeathLog {
public:
    // used: the death already happened on this machine.
    void Add(const DeathEvent& death, uint64_t teller, bool used, uint32_t now);
    // Marks and returns an unused record of this type within kPairRange, nearest first.
    bool Take(uint32_t area, uint32_t object, const float position[3], uint32_t now);
    // The same for a living NPC that may be the dead one. A record counts only once it was known for kUnpairedMs, so that
    // others can say that theirs lives, and not when it is older than aliveAt, when the NPC was last known alive elsewhere.
    bool TakeFor(uint32_t area, uint32_t object, const float position[3], const uint32_t* aliveAt, uint32_t now);
    // Whether an unused record fits, and when the latest of them was heard. Leaves out what is dead in the game of `except`.
    bool Open(uint32_t area, uint32_t object, const float position[3], uint64_t except, uint32_t* heardAt) const;
    // Whether something within `range` died here that lives in the game of `peer`.
    bool DeadOnlyHere(uint32_t area, uint32_t object, const float position[3], float range, uint64_t peer) const;
    // That game went back to a checkpoint or left: what is dead there is unknown.
    void PeerReloaded(uint64_t peer);
    // The local world went back to the checkpoint taken at `since`: later deaths did not happen here any more.
    void Reopen(uint32_t area, uint32_t since);
    // Nobody in the area remembers what died from `since` to `until`.
    void Drop(uint32_t area, uint32_t since, uint32_t until);
    size_t size() const { return count_; }
    const DeathEvent& at(size_t i) const { return entries_[i].death; }
    uint32_t when(size_t i) const { return entries_[i].at; }
    bool used(size_t i) const { return entries_[i].used; }

private:
    // at: when it died. usedAt: when it died in this game, which a reload to an earlier checkpoint undoes.
    // others: the same death as further games told it, at most once each.
    struct Told { uint64_t teller; uint32_t id; float position[3]; };
    struct Entry { DeathEvent death; uint64_t teller; uint32_t at, usedAt, heardAt; bool used; Told others[kMaxPeers]; size_t otherCount; uint64_t deadIn[kMaxPeers + 1]; } entries_[kDeathMax]{};
    static bool Fits(const Entry& e, uint32_t area, uint32_t object, const float position[3]);
    Entry* Nearest(uint32_t area, uint32_t object, const float position[3], const uint32_t* aliveAt, const uint32_t* now);
    static bool Knows(const Entry& e, const DeathEvent& death);
    static bool ToldBy(const Entry& e, uint64_t teller);
    static void SetDeadIn(Entry& e, uint64_t peer, bool dead);
    static bool DeadIn(const Entry& e, uint64_t peer);
    size_t count_ = 0;
};

// What the engine side must do after a step of the book. All ids in `local` are this machine's.
struct NpcOrders {
    struct Drive { uint32_t local; float position[3]; };
    struct Health { uint32_t local; int32_t hp; };
    struct Birth { uint32_t key, object; float position[3]; float yaw; int32_t hp; };
    Drive drives[kNpcMax];
    Health healths[kNpcMax];
    uint32_t kills[kNpcMax], removals[kNpcMax];
    Birth births[kOpenMax];
    size_t driveCount = 0, healthCount = 0, killCount = 0, removalCount = 0, birthCount = 0;
    EventMessage events[kNpcMax];  // deaths to everyone, the others to the deciding game
    size_t eventCount = 0;
    NpcEntry offers[kOpenMax];
    size_t offerCount = 0;
};

// Pairs local NPCs with the deciding game's list, or keeps the deciding game's own list.
class NpcBook {
public:
    explicit NpcBook(uint64_t self = 0) : self_(self) {}
    void SetSelf(uint64_t self) { self_ = self; }
    // Deciding: publishes locals through List(). Following: compares them with the last SetShared.
    // lara: the local player's position. Orders repeat every step until the locals show their effect.
    void Step(uint32_t now, uint32_t area, bool deciding, const float lara[3], const LocalNpc* locals, size_t count,
              DeathLog& deaths, NpcOrders& out);
    // marks: kMarks of the list. metAt: when the link to the deciding game began.
    void SetShared(uint64_t decider, const NpcEntry* entries, size_t count, const HitMark* marks, uint32_t metAt, uint32_t now);
    // kMaxPeers accounts, 0 for an empty slot: their marks are kept.
    void SetFriends(const uint32_t* accounts) { for (int i = 0; i < kMaxPeers; ++i) friends_[i] = accounts[i]; }
    // Deciding game: another machine's NPC that has no counterpart here.
    void Offer(uint64_t from, const NpcEntry& entry, uint32_t now);
    // Deciding game, also before its first step as one: damage reported by another machine.
    void Damage(uint64_t from, const DamageEvent& damage);
    // Deciding game: the NPC lives in another machine's game too.
    void Alive(uint32_t id, uint32_t now);
    // An id of the deciding game died.
    void Death(uint32_t sharedId);
    // Whether that death happens on this machine too: the id is paired here.
    bool SharedDies(uint32_t sharedId) const;
    // Another machine decides now, or this one: every pair is dissolved, copies made here stay as local NPCs.
    void Forget(uint32_t now, bool deciding);
    // False once a birth order lapsed, because its NPC died, left or was paired meanwhile.
    bool Wanted(uint32_t key) const;
    // Answer to NpcOrders::Birth; local 0 means it could not be created now. False: not wanted any more, remove it.
    bool Born(uint32_t key, uint32_t local, uint32_t now);
    // That machine's engine hands out its NPC ids again.
    void PeerReloaded(uint64_t peer);
    size_t List(NpcEntry* out) const;
    void Marks(HitMark (&out)[kMarks]) const;  // of that list
    void Clear();
    size_t paired() const;
    size_t missing() const { return missing_; }
    uint32_t SharedOf(uint32_t local) const;

private:
    struct Local {
        LocalNpc npc;
        uint32_t shared, since, originId, originPeer, hurtAt, diedAt, aliveAt;  // aliveAt: valid with aliveElsewhere
        int32_t hp, ordered, owed;  // last seen; last order; reported by others
        bool birthed, dead, kill, repeat, seen, aliveElsewhere, toldAlive, judged, doubtful, untold;  // untold: died here before it had a counterpart to report
    };
    struct Shared { NpcEntry entry; uint32_t since, firstAt, local; bool dead, failed, listed, told; };  // told: its death was reported from here, unpaired
    struct Birthing {
        uint32_t key, shared, originId, originPeer, at, local;
        NpcEntry entry;
        int tries;
        bool sent;
    };
    // Damage done in this game. It is kept after the deciding game counted it, because the next one may not have seen that.
    // number: 0 until it is told or this game decides, then fixed; hits_ and the messages keep the numbers in order.
    struct Hit { uint32_t local, number, at; int32_t amount; bool untold, contained; };
    void SetMark(HitMark (&marks)[kMarks], HitMark mark) const;
    static const HitMark* MarkOf(const HitMark* marks, uint32_t account);
    void AddHit(const Local& local, int32_t amount, uint32_t now);
    void DropHits(uint32_t local);
    int32_t NotContained(uint32_t local) const;
    void CompareHits(const HitMark* marks, uint32_t metAt);
    void TellHits(NpcOrders& out, uint32_t now);
    void TellHit(size_t i, uint32_t shared, NpcOrders& out);
    void TellAlive(Local& local, const Shared& shared, uint32_t area, const DeathLog& deaths, NpcOrders& out);
    // It died in another game: that death is used up and the enemy is to be killed here too.
    bool TakeDeathElsewhere(Local& local, uint32_t area, DeathLog& deaths, uint32_t now);
    Local* FindLocal(uint32_t id);
    Shared* FindShared(uint32_t id);
    void Pair(Local& local, Shared& shared);
    void Unpair(Local& local, uint32_t now);
    void Adopt(Local& local);
    void DropLocal(size_t i, uint32_t now);
    void Died(Local& local, uint32_t area, DeathLog& deaths, NpcOrders& out, uint32_t now);
    void Follow(uint32_t now, uint32_t area, const float lara[3], DeathLog& deaths, NpcOrders& out);
    void PairNearest();
    void TellDeaths(uint32_t now, NpcOrders& out);
    bool SameOrigin(const Local& local, const Shared& shared) const;
    void OpenBirth(const NpcEntry& entry, uint32_t shared, uint32_t originId, uint32_t originPeer, uint32_t now);
    void EmitBirths(uint32_t now, NpcOrders& out);

    Local locals_[kNpcMax]{};
    Shared shared_[kNpcMax]{};
    Birthing births_[kOpenMax]{};
    struct Origin { uint32_t id, peer, object; } failed_[32]{};  // offers this machine could not create
    size_t localCount_ = 0, sharedCount_ = 0, missing_ = 0;
    unsigned nextFailed_ = 0;
    uint32_t nextKey_ = 0;
    uint64_t self_, decider_ = 0;  // decider_: who sent the latest list
    uint32_t friends_[kMaxPeers]{};
    bool deciding_ = false;
    uint32_t listedAt_ = 0;  // of the latest list
    Hit hits_[kHitMax]{};
    size_t hitCount_ = 0;
    uint32_t number_ = 0;  // of this game's last hit
    HitMark marks_[kMarks]{}, listed_[kMarks]{};  // contained in the local health; in the latest list
    bool newDecider_ = true, newList_ = false;
};

// Story item types and abilities the local player gained, or a connected friend has. A friend's entries go with the link.
class ItemSet {
public:
    static constexpr size_t kMax = 32;
    static constexpr int kOwn = -1;
    // peer: the friend's slot. False when known or not shared.
    bool AddItem(ItemEvent item, int peer = kOwn);
    bool AddTrait(uint32_t id, int peer = kOwn);
    void ForgetPeer(int peer);
    // The local save does not hold it any more.
    void DisownItem(uint32_t type);
    void DisownTrait(uint32_t id);
    bool friendHasItem(size_t i) const { return itemFrom_[i] & ~1; }
    bool friendHasTrait(size_t i) const { return traitFrom_[i] & ~1; }
    bool ownItem(size_t i) const { return itemFrom_[i] & 1; }
    bool ownTrait(size_t i) const { return traitFrom_[i] & 1; }
    size_t items() const { return itemCount_; }
    size_t traits() const { return traitCount_; }
    ItemEvent item(size_t i) const { return items_[i]; }
    uint32_t trait(size_t i) const { return traits_[i]; }

private:
    ItemEvent items_[kMax]{};
    uint32_t traits_[kTraitCount]{};
    void Clear(uint8_t bits);
    uint8_t itemFrom_[kMax]{}, traitFrom_[kTraitCount]{};  // bit 0: the local player, bit 1 + slot: a friend
    size_t itemCount_ = 0, traitCount_ = 0;
};

// The local inventory by type: tells a newly gained story item from what the save already held.
class ItemWatch {
public:
    void Reset() { *this = {}; }
    // ready: the game finished filling the inventory. Returns items whose type the player did not have before.
    size_t Update(const ItemEvent* owned, size_t count, bool ready, uint32_t now, ItemEvent* gained, size_t max);
    bool baseline() const { return baseline_; }

private:
    bool had_[32]{}, baseline_ = false, waiting_ = false;
    uint32_t since_ = 0;
};
constexpr uint32_t kInventoryWaitMs = 10000;

// sure: an event that has to arrive; lossy: one that the next makes up for, so it must not hold up the others; npcs: a list of enemies.
enum class Lane : uint8_t { sure, lossy, npcs };
using WorldSendFn = void (*)(void* ctx, uint64_t to, Lane lane, const void* data, size_t size);

// Ties claims, book, deaths and items to the connected peers.
class World {
public:
    World(WorldSendFn send, void* ctx) : send_(send), ctx_(ctx) {}
    void SetSelf(uint64_t self);
    // Every tick, after Peers::Tick.
    // savedAt: identifies the save a reload would go back to, 0 when unknown.
    void Tick(uint32_t now, const Peers& peers, const Snapshot& local, uint64_t savedAt);
    void ReceiveNpcs(const Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now);
    // True when message holds a valid event of a linked peer that the caller has to act on too (scenes, inputs, items, traits, reloads).
    bool ReceiveEvent(const Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now, EventMessage& message);
    // Engine side, every frame of play: the live NPC pool in, orders out.
    void Step(uint32_t now, const Peers& peers, const float lara[3], const LocalNpc* locals, size_t count, NpcOrders& out);
    void SendToAll(const Peers& peers, EventMessage& message);
    void ShareItem(const Peers& peers, ItemEvent item);
    void ShareTrait(const Peers& peers, uint32_t id);
    // What the local Lara wears, as often as wanted: friends hear of a change, and new ones of all of it.
    void ShareCostume(const Peers& peers, const CostumeEvent& costume, uint32_t now);
    // Object 0 until the friend of this slot told.
    const CostumeEvent& costume(int peer) const { return costumes_[peer]; }
    // The same for what hangs on her; count 0: nothing, or not told.
    void ShareGear(const Peers& peers, const GearEvent& gear, uint32_t now);
    const GearEvent& gear(int peer) const { return gears_[peer]; }
    const AreaClaim& claim() const { return claim_; }
    NpcBook& book() { return book_; }
    const NpcBook& book() const { return book_; }
    const DeathLog& deaths() const { return deaths_; }
    ItemSet& items() { return items_; }
    // Rises whenever the local world went back to a checkpoint.
    uint32_t reloads() const { return reloads_; }
    // Rises whenever play stopped, also for another level or save.
    uint32_t leaves() const { return leaves_; }
    // Rises with every new checkpoint or save.
    uint32_t checkpoints() const { return checkpoints_; }

private:
    void Send(uint64_t to, EventMessage& message);
    void NotePlay(uint32_t now, const Peers& peers, const Snapshot& local, uint64_t savedAt);
    void ForgetPeer(int i);
    void Greet(uint64_t peer, uint32_t now);
    void SendNpcs(const Peers& peers);
    void Reloaded(uint32_t now, const Peers& peers);
    void DropIfAllReloaded(uint32_t now, const Peers& peers);
    WorldSendFn send_;
    void* ctx_;
    AreaClaim claim_;
    NpcBook book_;
    DeathLog deaths_;
    ItemSet items_;
    CostumeEvent costume_{}, costumes_[kMaxPeers]{};
    GearEvent gear_{}, gears_[kMaxPeers]{};
    uint32_t costumeAt_ = 0, gearAt_ = 0;
    NpcAssembler lists_[kMaxPeers];
    uint64_t listPeer_[kMaxPeers]{}, greeted_[kMaxPeers]{};
    uint32_t metAt_[kMaxPeers]{};
    struct Reload { uint32_t at, area; };  // at 0: none heard of
    Reload reload_{}, peerReload_[kMaxPeers]{};
    uint32_t peerArea_[kMaxPeers]{};  // where that friend last played
    NpcEntry offers_[kOpenMax]{};
    size_t offerCount_ = 0;
    uint32_t notDecidingAt_ = 0;  // the last time this game did not decide
    bool paused_ = false;
    uint32_t sequence_ = 0, sentAt_ = 0, checkpointAt_ = 0, reopenedFrom_ = 0, reloads_ = 0, leaves_ = 0, playedArea_ = 0, checkpoints_ = 0;
    uint64_t savedAt_ = 0;
    int32_t checkpointUnit_ = -1, checkpoint_ = -1;
    uint64_t followed_ = 0;
    PlayGap gap_;
    bool left_ = false, wasDead_ = false;
};

// Only a peer with a live link may send: the reliable channel can beat the first state packet.
bool Linked(const Peers& peers, uint64_t from);

}  // namespace coop
