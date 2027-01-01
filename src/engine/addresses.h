#pragma once
#include <stdint.h>
#include <windows.h>
#include "core/addresses.h"

// Every address of the game the mod uses, by a name of its own. RVAs of Steam build 9573671: check game::Matches first.
// A pointer into the game is a uintptr_t; the first parameter of a Thiscall is the object.
namespace engine {

struct alignas(16) Vector { float x, y, z, w; };
struct Callback;
struct BirthParams;
using FamilyFn = void (__cdecl*)(void*, void*);
using QueryFn = uint32_t (__cdecl*)(void*, uint32_t);
using MessageFn = void (__cdecl*)(void*, uint32_t, uint32_t);

inline uintptr_t Base() {
    static const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    return base;
}

// Two templates, not one over the pointer type: the compiler mangles __cdecl and __thiscall pointers alike.
template<class F> struct Cdecl;
template<class R, class... A> struct Cdecl<R(A...)> {
    uint32_t rva;
    R operator()(A... a) const { return reinterpret_cast<R (__cdecl*)(A...)>(Base() + rva)(a...); }
};
template<class F> struct Thiscall;
template<class R, class... A> struct Thiscall<R(A...)> {
    uint32_t rva;
    R operator()(A... a) const { return reinterpret_cast<R (__thiscall*)(A...)>(Base() + rva)(a...); }
};

// Under what the game keeps a number of its scripts in the save.
struct LastingName { uint32_t owner, part; uint16_t name; int8_t kind; uint8_t unused[5]; };
static_assert(sizeof(LastingName) == 16, "passed by value");

namespace fn {

// Instances and their parts; a part an instance lacks is 0.
constexpr Cdecl<uintptr_t(uint64_t)> InstanceOfHandle{0xdd930};
constexpr Cdecl<uintptr_t(int)> InstanceWithId{0x2f3240};
constexpr Cdecl<uintptr_t(uintptr_t)> HealthOf{0xdd8d0}, NpcPartOf{0x1d8770}, ClothOf{0x118f10};
constexpr Thiscall<uintptr_t(uintptr_t)> AnimationPart{0x2f44a0}, CollisionPart{0x2f4810}, DrawablePart{0x2f48d0}, EffectPart{0x2f4910}, LinkPart{0x2f49f0},
    ObjectPart{0x2f50c0}, StreamPart{0x2f5760}, TransformPart{0x2f5990};
constexpr Cdecl<uintptr_t(BirthParams*)> CreateInstance{0x3203c0};
constexpr Cdecl<uintptr_t(uintptr_t object, uintptr_t data, uint32_t, int unit, Vector*, Vector* rotation, int)> CreateNpc{0x48ddc0};
constexpr Cdecl<uintptr_t(uintptr_t placement, int unit, int, void*)> CreatePlaced{0x2f7880};
constexpr Cdecl<uintptr_t(int unit, int id)> PlacementOf{0x2f3450};
constexpr Thiscall<void(uintptr_t)> RetireInstance{0x2f10d0};
constexpr Thiscall<void(uintptr_t)> EndRemovalDelay{0x2eef70};
constexpr Thiscall<void(uintptr_t, uintptr_t instance)> PlayerRemoved{0x33f910};
constexpr Thiscall<void(uintptr_t, Vector*)> MoveTo{0x2f96c0}, TurnTo{0x2fe260};
constexpr Thiscall<void(uintptr_t npc, Vector*, int how, const char* why)> MoveNpc{0x3ae370};
constexpr Thiscall<void(uintptr_t, int message, int value)> PostToInstance{0x2f97d0};
constexpr Cdecl<void(uintptr_t)> LeaveTriggers{0x313d30};
constexpr Cdecl<void(int family, FamilyFn, FamilyFn, FamilyFn, FamilyFn, FamilyFn, QueryFn, MessageFn, FamilyFn)> AddFamily{0x1d5510};
constexpr Thiscall<void(Callback*)> AddUpdateCallback{0x13ff90};

// Objects, counted loads.
constexpr Cdecl<uintptr_t(int id)> LoadedObject{0x1c8f80};
constexpr Cdecl<bool(int id)> RequestObject{0x1cfae0};
constexpr Cdecl<void(int id)> DropObject{0x1d55e0};
constexpr Thiscall<bool(uint32_t unused, uint32_t library)> CountLibrary{0x28d180};
constexpr Cdecl<uint32_t(uint32_t resource)> CountResource{0x291870};
constexpr Cdecl<bool(uint32_t resource, uint32_t listener)> DropResource{0x293490};

// What hangs on an instance.
constexpr Thiscall<void(uintptr_t link, uintptr_t holder, int atKind, int at, int byKind, int by)> HangOn{0x2f9140};
constexpr Thiscall<void(uintptr_t link)> TakeOff{0x2fee00};
constexpr Cdecl<void(uintptr_t link, uintptr_t instance, uintptr_t matrices, uint32_t bones)> FollowHolder{0x2f99f0};

// Drawing.
constexpr Thiscall<bool(void* drawable, void* matrix, void* info)> PrepareDraw{0x2ecce0};
constexpr Thiscall<void(void* drawable, void* matrix, void* info)> DrawModel{0x2efc40};
constexpr Thiscall<void(uintptr_t rope)> RopeGoes{0x30db60};
constexpr Thiscall<void(uintptr_t rope, const Vector* from, const Vector* to, const void* look)> StretchRope{0x61cb20};
constexpr Cdecl<uintptr_t(uintptr_t instance)> CreateRope{0x16bbb0};  // an entity of the drawn world; no instance: of no unit
constexpr Thiscall<void(uintptr_t entity, bool)> SwitchEntity{0x2af7b0};
constexpr Thiscall<void(uintptr_t entity)> UpdateEntity{0x2b63f0}, ReleaseEntity{0x2ad160};
constexpr Thiscall<void(uintptr_t rope, void* matrix, void* info)> DrawRope{0x617cc0};
constexpr Thiscall<void(uintptr_t drawable)> ChoosePasses{0x2fe2a0};
constexpr Thiscall<void(uintptr_t drawable, float (*values)[4], uint32_t channels, uint32_t bones)> SetBoneValues{0x2fd910};
constexpr Thiscall<uintptr_t(uintptr_t device, uintptr_t mesh)> NewMeshInstance{0x2200d0};
constexpr Thiscall<void(uintptr_t meshInstance, uintptr_t own, uintptr_t shown)> SwapMaterial{0x1ffde0};
constexpr Thiscall<void(uintptr_t drawable, bool on, uint64_t hiddenGroups, const float (*colours)[4])> SetClothes{0x2f0e10};
constexpr Thiscall<uintptr_t(uintptr_t unused, uint32_t id)> MaterialWithId{0x28bb60};
constexpr Thiscall<void*(void*)> InitHairPart{0x23b040};
constexpr Cdecl<void(uint32_t batch, void* part, uint32_t group, uint32_t header)> FillHairPart{0x22afc0};
constexpr Thiscall<void*(uintptr_t mesh, uint32_t how)> DeleteDrawnMesh{0x219810}, DeleteDrawnMeshFromBase{0x218bb6};  // the second for the base at +4
constexpr Cdecl<void(void*)> Delete{0x2e61e0};
constexpr Cdecl<int(uintptr_t instance, uint32_t bone, float* matrix, bool)> PlaceOfBone{0x1223c0};

// Collision.
constexpr Thiscall<void(uintptr_t collision)> LetCollide{0x12eb40}, StopColliding{0x12ebc0};
constexpr Cdecl<bool(void* mesh, uint8_t* a, uint8_t* b)> MissileMeets{0x4619f0};
constexpr Thiscall<uint32_t(void* type, uint32_t mesh, int resource, uint32_t mask, uint32_t version, uint32_t size, bool* there)> BeginMesh{0x28fcf0};
constexpr Thiscall<void(void* type, uint32_t mesh, uint32_t address)> UnloadMesh{0x28f500}, CancelMesh{0x28c300};

// Animation, health, struggles.
constexpr Thiscall<void(uintptr_t animation)> FreezeAnimation{0xd4470};
constexpr Thiscall<int(uintptr_t animation, int)> AnimationGoal{0xd7620};
constexpr Cdecl<const char*(char* out, const char* name)> GoalNamed{0xda440};
constexpr Thiscall<void(uintptr_t health, void* damage)> NoteDamage{0x1d7270};
constexpr Thiscall<int(uintptr_t health, int change, bool, void*, bool)> ChangeHealth{0x1c17c0};
constexpr Thiscall<void(uintptr_t health, int)> PutHitPoints{0x1d7420};
constexpr Cdecl<bool(uintptr_t instance)> IsStruggling{0x5393b0};
constexpr Cdecl<uintptr_t(uintptr_t instance)> StruggleOf{0x535350};
constexpr Thiscall<uintptr_t(uintptr_t player)> MarkupHeld{0x569df0};  // the ledge, pole or rope she holds on to
constexpr Cdecl<void(uintptr_t player, Vector*)> TeleportLara{0x58e9c0};

// Scenes. A reference is what scripts hold; the handler plays one.
constexpr Cdecl<uintptr_t(uint32_t unit, uint32_t cine)> SceneReference{0x190180};
constexpr Thiscall<void(uintptr_t reference)> DropScene{0x196280};
constexpr Thiscall<bool(uintptr_t reference, bool waits)> LoadScene{0x18e0a0};
constexpr Thiscall<bool(uintptr_t reference, bool loadIfNeeded)> PlayScene{0x195a90};
constexpr Cdecl<uintptr_t(uint32_t stream)> SceneStream{0x2f0b20};
constexpr Cdecl<void(uint32_t stream)> StopScene{0x2f0d50};
constexpr Cdecl<uintptr_t(int id, int thing)> SceneThing{0x3c3ca0};  // of Lara, id -1: what she holds, or herself
constexpr Cdecl<bool()> AnySceneRuns{0x1137d0};
constexpr Thiscall<bool(uintptr_t handler)> SceneFramesOver{0x113480}, SceneMovesLara{0x115be0}, SceneCanPlay{0x117550};
constexpr Cdecl<void(void* self, int argc, uint8_t* args, void* result)> ScriptPlaysScene{0x6f2c30};
constexpr Thiscall<bool(void* self, void* type)> InitSceneType{0x6df160};
constexpr Thiscall<void(void* self, int number, void* call)> BindScriptCall{0x2c4720};

// Nodes of the scripts.
constexpr Thiscall<void(void* node, int message, void* data)> RunAddAbility{0x4aeb30}, RunTimedAction{0x4b5530}, RunAlternateAction{0x4b8870},
    RunMiscInput{0x4ba410}, RunPictureOn{0x4ce640}, RunPicturePart{0x4a7650}, RunPictureOff{0x4ab8d0}, RunEffect{0x4b3b90}, RunSwapMesh{0x4a8e80}, RunHairLook{0x4c7bd0},
    RunPiece{0x4afb10}, RunGiveAmount{0x4bc120}, RunObjective{0x4bfd00}, RunScripted{0x4a1490}, RunOnce{0x4a5c70};
constexpr Thiscall<void(uintptr_t node, int output, const void* data, int type)> SendOutput{0x4a0810};

// Lara's experience, and the numbers of the scripts in the save.
constexpr Thiscall<void(uintptr_t growth, uint32_t amount, bool silent, const char* text, const char* source, bool, bool shownOnly, float, float, int)>
    AddExperience{0x55a580};
constexpr Thiscall<int(uintptr_t numbers, LastingName, int otherwise)> LastingNumber{0x18fdf0};
constexpr Thiscall<void(uintptr_t numbers, LastingName, int value)> SetLastingNumber{0x198860};
constexpr Thiscall<bool(uintptr_t save, int id)> GoneForGood{0x296430};  // a placed object that broke or died: it is never made again
constexpr Thiscall<bool(uintptr_t flag)> LastingFlag{0x1900d0};  // of a node that has read it from the save
constexpr Thiscall<uintptr_t(uintptr_t all, uint32_t id)> ObjectiveOf{0x6abcb0};

// The picture's colours, blur, fog and so on. A set has a record for every kind and priority.
constexpr Cdecl<uintptr_t(uint32_t id)> ResourceData{0x28bce0};  // of a loaded block of values, else 0
constexpr Thiscall<void(uintptr_t set, const void* block, uint32_t id, uintptr_t target, uint32_t bone, float seconds, int ease, int priority, const char*)>
    ApplyPicture{0x616860};
constexpr Thiscall<void(uintptr_t set, float seconds, int ease, int kind, int priority)> ReleasePicture{0x2fc050};

// Effects of an instance: emitters of sparks, smoke, blood, and lights. Each has the number of a group, by which it can be ended.
// data: of an entry of a list of effects.
constexpr Cdecl<uintptr_t(uintptr_t instance, uintptr_t object, uintptr_t library, uintptr_t data, int, void* given, bool, int, bool)> StartEffect{0x279080};
constexpr Cdecl<void(uintptr_t data, uintptr_t instance, const float* place, uint32_t number, int16_t, bool, float, bool)> StartSound{0x2f2790};
constexpr Cdecl<void(uintptr_t instance, int group)> EndEffects{0x278590};  // what flies already stays to its end
constexpr Cdecl<void(uint32_t number, bool onlyItsLoop)> StopRumble{0x14bfd0};
constexpr Thiscall<void(uint32_t* handle, uintptr_t sound)> HoldSound{0x2cb220};
constexpr Thiscall<void(uintptr_t sound, int how)> EndSound{0x2d2da0};

// Level pieces and saves.
constexpr Cdecl<uintptr_t(uint32_t id)> UnitWithId{0x316ad0};
constexpr Cdecl<bool(uint32_t id)> UnitLoads{0x319320};  // or is loaded
constexpr Cdecl<void(uintptr_t name)> LoadNeighbour{0x3178f0};  // of the unit Lara is in; any other name is ignored
constexpr Cdecl<uintptr_t()> PieceManager{0x322e90};
constexpr Thiscall<void(uintptr_t manager, int unit, int piece)> ShowPiece{0x322790}, DropPiece{0x322ba0}, HidePiece{0x323060};
constexpr Thiscall<uintptr_t(uintptr_t save, int id)> SavedActor{0x2962b0};
constexpr Thiscall<void(uintptr_t manager, bool)> WriteSave{0x33fd30};

// The controller: a source is the player's own device or the network.
constexpr Thiscall<void(uintptr_t controller, int source)> SourceOn{0x32aa10}, SourceOff{0x32a0a0};
constexpr Thiscall<void(uintptr_t controller, int source, int action, bool down)> PressAction{0x342650};
constexpr Thiscall<void(uintptr_t controller, int source, int action, float amount)> PushAction{0x342700};
constexpr Thiscall<void(uintptr_t controller, int source, int action, Vector*, bool)> PointAction{0x342950};

// Outfits, items, abilities.
constexpr Thiscall<bool(uintptr_t manager, uintptr_t lara, int* number, int* state, bool* scene)> OutfitWorn{0x3485b0};
constexpr Thiscall<uintptr_t(uintptr_t manager, int laraObject, int number, int state, const char*)> OutfitEntry{0x348620};
constexpr Thiscall<uint32_t(uintptr_t manager, uintptr_t lara, int number, int state, bool scene, bool releasePreloaded, bool oldGoesFirst)> ChangeOutfit{0x348b20};
constexpr Thiscall<bool(uintptr_t dlc, uintptr_t pack, uintptr_t licence)> OwnsContent{0x3c9d50};
constexpr Cdecl<int()> AbilityCount{0x32e9e0};
constexpr Cdecl<uintptr_t(int index)> AbilityAt{0x330140};
constexpr Thiscall<uintptr_t(uintptr_t player)> LastingData{0x56df00};
constexpr Thiscall<bool(uintptr_t data, uint16_t ability)> OwnsAbility{0x574730};
constexpr Thiscall<void(uintptr_t data, uint16_t ability, bool, bool)> AddAbility{0x56fba0};
constexpr Thiscall<int(uintptr_t inventory, int object)> ItemTypeOf{0x43fcf0};
constexpr Thiscall<bool(uintptr_t inventory, int type)> OwnsItem{0x4474a0};
constexpr Thiscall<bool(uintptr_t inventory, int object, uint32_t count, int, bool)> AddItem{0x44d600};

// Only the self-test calls these.
constexpr Thiscall<int(void* pad)> PadMotors{0x14a670};
constexpr Thiscall<int(void* pad, int motor)> PadMotorKind{0x14a5a0};
constexpr Thiscall<void(void* pad, int motor, float strength)> SetPadMotor{0x14ebd0};
constexpr Cdecl<int(int group, int allowed, bool)> LimitActions{0x1493f0};
constexpr Cdecl<uintptr_t(uint32_t slot)> SlotProgress{0x296f80};
constexpr Cdecl<void()> AskToSave{0x297610};
constexpr Cdecl<void(int sounds)> PauseWorld{0x699bb0}, EndPauseWorld{0x64f170};  // as a tutorial does
constexpr Thiscall<float(uintptr_t stream)> StreamTime{0x2d5510};
constexpr Cdecl<void(int)> MusicVolume{0x2dd900}, EffectsVolume{0x2ddab0}, SpeechVolume{0x2ddaf0};
constexpr Cdecl<uintptr_t()> MarkupLists{0x308570};
constexpr Thiscall<Vector*(uintptr_t markup, Vector* out, int segment)> MarkupFacing{0x309080};
constexpr Thiscall<bool(uintptr_t markup, int segment, Vector* from, Vector* to)> MarkupSegment{0x309f00};
constexpr Thiscall<bool(uintptr_t markup)> MarkupIsOn{0x30be60};
constexpr Cdecl<void(char* name, uintptr_t levelState, int how, bool)> LeaveForLevel{0x33fa70};
constexpr Cdecl<void(int checkpoint)> StartAtCheckpoint{0x318b10};  // the next level only; one it does not have is ignored
constexpr Thiscall<int(uintptr_t inventory)> WeaponInHand{0x43e780};
constexpr Thiscall<uint32_t*(uintptr_t inventory, uint32_t* out)> AmmoKind{0x442620};
constexpr Thiscall<uint16_t(uintptr_t inventory, const uint32_t* kind)> AmmoLeft{0x43d2f0};
constexpr Thiscall<uintptr_t(uintptr_t manager, uint32_t)> CameraPart{0xfe060};
constexpr Thiscall<uintptr_t(uintptr_t camera)> AimCamera{0xfe4d0}, ActiveCamera{0xfe5e0};
constexpr Thiscall<float(uintptr_t camera)> AimPitch{0x5187e0}, AimYaw{0x5188c0};
constexpr Thiscall<void(uintptr_t camera, float angle, float, int)> SetAimPitch{0x523740}, SetAimYaw{0x523940};
constexpr Thiscall<void(uintptr_t control)> LockInput{0x5663d0}, UnlockInput{0x567e60};
constexpr Thiscall<bool(uintptr_t saves, int slot)> SlotIsUsed{0x63e060};
constexpr Thiscall<void(uintptr_t menu, signed char)> MainMenuChosen{0x67a8b0}, SaveListChosen{0x67b0e0};
constexpr Cdecl<bool()> FilmPlays{0x185b50};
constexpr Cdecl<void()> StopFilm{0x186b10};  // as a player who skips it

}  // namespace fn

// Code that is only compared with what the mod knows, to recognise the build.
namespace code {

constexpr uint32_t kReadBoneCount = 0x22dc00, kFreeMeshInstance = 0x22f5b0, kReadMesh = 0x91c310;
constexpr uint32_t kRendererSettings = 0x241af0;
constexpr uint32_t kSkipsUnsaved = 0x298400;        // the test of the bit KeepFromSave sets
constexpr uint32_t kReadsPartList = 0x321e04;       // of BirthParams
constexpr uint32_t kReadOutfits = 0x3485a0, kReadDlc = 0x3c9e90;  // each returns the global of that name below
constexpr uint32_t kWritesAreaName = 0x33fab0;
constexpr uint32_t kCountsShot = 0x43ae2f;

}  // namespace code

namespace at {

constexpr uint32_t kDrawables = 0xc825d0, kDrawableSize = 0x110;  // one per instance slot
constexpr uint32_t kFirstInstance = 0x1dbcff8;
constexpr uint32_t kGameShell = 0x107c890;
constexpr uint32_t kInput = 0x107fa14, kActionLimits = 0x107fa38;
constexpr uint32_t kObjects = 0x11e1ed8;
constexpr uint32_t kRenderDevice = 0x130f4d0, kHairResetTimer = 0x1711400, kRenderDevices = 0x1712270, kRenderer = 0x1712664;
constexpr uint32_t kMaterials = 0x1cdcde8, kMaterialsSize = 0x1cdcdf4;
constexpr uint32_t kLibraries = 0x1cdce80, kFiles = 0x1cdce30, kSections = 0x1cdd020;  // tables of shader libraries, of loaded files and of their resources, laid out as the one of the materials
constexpr uint32_t kStorySave = 0x1cdd540;
constexpr uint32_t kLastingValues = 0x11df97c;                            // of the scripts: numbers, flags, fractions
constexpr uint32_t kObjectives = 0x20d0840;
constexpr uint32_t kSceneStreams = 0x1ce06ac;
constexpr uint32_t kPhysics = 0x1ddbaec;
constexpr uint32_t kSaveWriter = 0x1ddbc2c;
constexpr uint32_t kLoadingScreen = 0x1ddbc51;
constexpr uint32_t kSceneHandler = 0x1ddbf7c;
constexpr uint32_t kOutfits = 0x1ddca40;
constexpr uint32_t kDlc = 0x1e96f60;
constexpr uint32_t kPicture = 0x20ccdc0;
constexpr uint32_t kVibration = 0xb022f4;                               // the player's setting
constexpr uint32_t kHairShared = 0x1711a5c;  // bit 0 and 1: the buffers all simulated hair shares are there
constexpr uint32_t kHairLook = 0x1711744;                               // of all simulated hair
constexpr uint32_t kSaveInfo = 0x1cdd540;
constexpr uint32_t kGraphs = 0x1183870;                                 // the first script graph of those that live
constexpr uint32_t kEffects = 0x1b15190, kEffectFrames = 0x1b15194;     // kEffectFrames: passed since the last update
constexpr uint32_t kLights = 0x1dc1ad8, kLightCount = 0x1dc18d0, kLightSize = 0x30, kLightMax = 128;
constexpr uint32_t kRumble = 0x10c4580;                                 // what shakes the controller
constexpr uint32_t kSounds = 0xc5aac8, kFreeHandle = 0x1d0a1a0;
// Only the self-test reads these.
constexpr uint32_t kCameras = 0xed5a10, kWindow = 0x107cd58, kSceneReferences = 0x11dfae0, kSaveAsked = 0x1cdec44, kSaveIsPartial = 0x1cdec45,
    kSound = 0x1ce08c0, kSaveSlots = 0x20cef60, kMenus = 0x20cf83c;

}  // namespace at

// Tables of virtual functions.
namespace table {

constexpr uint32_t kRenderMesh = 0x96f804, kMeshInstance = 0x96f854, kDrawable = 0x97b1b8, kRope = 0x992fb4;
constexpr uint32_t kMainMenu = 0x99925c, kSaveList = 0x9992e0;
constexpr uint32_t kTriggerPlane = 0x968794, kTriggerVolume = 0x968804;
// Nodes of the scripts, by class. The first hears what the engine does to an object. The second passes signals to and from the
// two ends of the object's own script.
constexpr uint32_t kInstanceNode = 0x986998, kPlacedNode = 0x98758c, kOnce = 0x986f8c, kCondition = 0x9873b4, kConditionalRoute = 0x987818, kOnChange = 0x9884dc,
    kBlocker = 0x988168, kHold = 0x9898fc, kHoldAll = 0x98a174, kDelay = 0x987a44, kReceiveMessage = 0x9870b0, kSendMessage = 0x98a2f8,
    kScriptEntry = 0x987c4c, kScriptExit = 0x988158, kButtons = 0x989190, kInMovement = 0x989140, kSavedValue = 0x98a5b4;

}  // namespace table

// Single entries of such tables that the mod replaces, by what stands there.
namespace slot {

constexpr uint32_t kSceneCanPlay = 0x9646a8, kSceneFramesOver = 0x9646ac;
constexpr uint32_t kSceneThing = 0xed5bc0;  // set by the game at its start
constexpr uint32_t kBeginMesh = 0x9762f4, kUnloadMesh = 0x976304, kCancelMesh = 0x976314;
constexpr uint32_t kPlayerRemoved = 0x97c524;
constexpr uint32_t kRopeGoes = 0x992fb4, kDrawRope = 0x992fe8, kSwitchEntity = 0x977584;
constexpr uint32_t kAddAbility = 0x987afc, kTimedAction = 0x988344, kAlternateAction = 0x988fd8, kMiscInput = 0x989094;
constexpr uint32_t kPicturePart = 0x9870c4, kPictureOff = 0x9875a4, kPictureOn = 0x98a6f4;
constexpr uint32_t kDeleteDrawnMesh = 0x96f818, kDeleteDrawnMeshFromBase = 0x96f84c;
constexpr uint32_t kHairLook = 0x989f80, kEffect = 0x988254, kSwapMesh = 0x987244;
constexpr uint32_t kGiveAmount = 0x989330, kObjective = 0x989668;
constexpr uint32_t kScripted = 0x986b84;  // the nodes whose work a script type does
constexpr uint32_t kInitSceneType = 0x9a1c98;
// For the self-test, down to the imports from user32.
constexpr uint32_t kPadMotors = 0x967004, kPadMotorKind = 0x967008, kSetPadMotor = 0x96700c, kPiece = 0x987dc4;
constexpr uint32_t kSetActiveWindow = 0x955570, kSetFocus = 0x9555d4, kGetForegroundWindow = 0x9555ec, kSetForegroundWindow = 0x9555f0,
    kSetWindowPlacement = 0x955608, kSetWindowPos = 0x955638, kShowWindow = 0x95563c, kCreateWindow = 0x955644, kShowCursor = 0x955674,
    kSetCursorPos = 0x955678, kClipCursor = 0x955684;

}  // namespace slot

}  // namespace engine
