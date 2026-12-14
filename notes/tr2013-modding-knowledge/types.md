# Type layouts

Full layouts of the structures, classes and enums the topic notes name (**listed**: taken as a whole, not checked field by field). Offsets are hex; gaps are bytes with no known field.

## First used in player-and-instances.md

### AGInstance1stLocalPlayerNode

struct, size 0x20

```
0x1c Instance1stLocalPlayerIDNode * m_pDtpNodeData
```

### AGLocalPlayerNode

struct, size 0x38

```
0x20 ActionGraphInstanceHandle m_player_Instance
0x30 bool m_outputOnInit
```

### AGSpawnManager

struct, size 0x48

```
0x20 ActionGraphInstanceHandle m_hSpawnManager
0x30 ActionGraphInstanceHandle m_hNewChild
0x40 SpawnManagerNode * m_pDtpData
0x44 uint m_spawnList
```

### Allocator

struct, size 0x14

```
0x4 char * m_name
0x8 Allocator * m_next
0xc Allocator * m_prev
0x10 void * m_allocId
```

### ControllerID

enum

```
ControllerID_kController1=0
ControllerID_kController2=1
ControllerID_kController3=2
ControllerID_kController4=3
ControllerID_kControllerMax=4
ControllerID_kNetworkController=4
ControllerID_kParent=4294967294
ControllerID_kNullController=4294967295
```

### CustomSpawnLocation

struct, size 0x40

```
0x0 Vector3 localPos
0x10 Euler localRot
0x20 uint spawnInputAction
0x24 uint despawnInputAction
0x28 uint m_numNamedValues
0x2c NamedValue_Set * m_namedValues
0x30 uint nextSpawnTime
0x34 GameData game
```

### DamageData

struct, size 0xB0

```
0x0 int damage
0x4 DamageType damageType
0x8 DamageDisbursement damageDisbursement
0xc HitReactType hitReactType
0x10 DamageArmorOverrideEnum damageArmorOverride
0x14 DamageArmorOverrideUnion damageArmorOverrideParam
0x20 Vector3 damagePoint
0x30 Vector3 damagePrimCenterPos
0x40 Quat damagePrimRot
0x50 Vector3 damageDirection
0x60 InstanceHandle hAttackerInstance
0x68 InstanceHandle hAttackerOwnerInstance
0x70 InstanceHandle hBlameInstance
0x78 NetObjectHandle hAttackerNetPlayerInfo
0x80 HPrim * pAttackerHPrim
0x84 HPrim * pVictimHPrim
0x88 int timeValidMS
0x8c float throwEnergy
0x90 float damageAngle
0x94 float damageAnglePrim
0x98 int damageActualInflicted
0x9c short hPrimType
0x9e short hPrimCDXIndex
0xa0 short damageCanNotKillHealthPrimIndex
0xa2 short damageCanNotKillModifierIndex
0xa4 float damageCanNotKillCounterMs
0xa8 short hPrimIndex
0xaa ushort:1 NoHitReactTranslation
0xaa ushort:1 IgnoreInvincibility
0xaa ushort:1 isBallisticThrow
0xaa ushort:1 hasExplosionData
0xaa ushort:1 damageIgnoresHealthStates
0xaa ushort:1 damageCanNotKill
0xaa ushort:1 damageHurtsAllies
0xaa ushort:1 checkForCoverSafety
0xab ushort:1 causedByMeleeAttack
0xab ushort:1 canAwardHeadshotBonus
0xab ushort:1 noKillOptionActivated
0xab ushort:1 isLocalDamagePreview
```

### EventSystem

struct, size 0x44

```
0x0 HashMap<unsigned___int64,DLList<ListenerContainer>_> m_immediateCallbacksMap
0x14 EventSysObjMgr * m_eventSysObjMgr
0x18 HashMap<unsigned_int,EventNode> m_eventNodeMap
0x2c bool m_updateInProgress
0x30 SimpleLinkedList * m_nodesWithMessages
0x34 SimpleLinkedList * m_nodesWithMessagesNext
0x38 DLList<ListenerContainer> m_broadcastImmediateCallbacks
0x3c DLList<ListenerContainer> m_broadcastQueuedCallbacks
0x40 uint m_currentEvent
```

### FilteredInput

struct, size 0x3A0

```
0x0 Instance * m_pPlayerInstance
0x4 FilteredInput * m_filters
0x8 float[2] m_facingDir
0x10 float[2][2] m_ax
0x20 float[2][2] m_ay
0x30 Stick m_stick
0x60 Stick m_stick_locked
0x90 Stick * m_p_stick_default
0xa0 ControlMode m_currentMode
0x110 FilteredInput * m_prev
0x114 FilteredInput * m_next
0x118 uint m_stickID
0x11c uint m_flags
0x120 float m_dir
0x130 Vector3 m_screenUp
0x140 Vector3 m_screenRight
0x150 Vector3 m_worldRight
0x160 Vector3 m_worldForward
0x170 Vector3 m_worldUp
0x180 Vector3 m_worldPos
0x190 Vector3 m_cachedMarkupNormal
0x1a0 bool m_bMarkupNormalCached
0x1a4 float[6] m_unlockAngle
0x1bc int m_unlockAngleIdx
0x1c0 float m_upAngle
0x1c4 bool m_unlockRequested
0x1c5 bool m_passedThreshold
0x1c6 bool m_preventingHorizonFlip
0x1c8 StickFilterEvalData[6] m_EvalData
0x2a0 InputTrackerEntry[10] m_trackerData
0x390 int m_currentTrackerEntry
```

### Flags

enum

```
NoFlags=0
IntroGraphFlag=1
UberObjectSectionFlag=2
```

### GlobalEnum

struct, size 0x4

```
0x0 uint m_value
```

### GlobalSaveTracker

struct, size 0x7CD8

```
0x0 SaveGameHeader header
0xf8 short controllerConfig
0xfa short language
0xfc short subtitleLanguage
0xfe short voiceLanguage
0x100 short gameDifficultyLevel
0x104 uint CurrentBirthID
0x108 uchar invertCameraX
0x109 uchar invertCameraY
0x10a uchar invertAimX
0x10b uchar invertAimY
0x10c uchar combatMode
0x10d uchar swimMode
0x10e short playerCostume
0x110 uint saveFlags
0x114 SaveGameFlow mainFlow
0x12c char[64] musicName
0x16c uint musicVolume
0x170 uint soundVolume
0x174 uint voVolume
0x178 int reverbType
0x17c int reverbVolume
0x180 ChapterSaveData[18] saveChapter
0x258 short pickedUpRewardCount
0x25a short[140] pickedUpRewards
0x374 PlayerSaveData[8] playerSaveData
```

### Handle

struct, size 0x2C

```
0x0 basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t>_> type_name
0x18 int handle
0x1c uint attributes
0x20 uint granted_access
0x24 uint pointer_count
0x28 uint handle_count
```

### HealthComponent

struct, size 0x310

```
0x10 Instance * m_pInstance
0x14 uint m_flags
0x18 int m_hitPoints
0x1c int m_maxHitPoints
0x20 HealthComponent * m_pHealthData
0x24 uint m_lastHurtTime
0x30 DamageData m_damageData
0xe0 ExplosionData m_explosionData
0x140 ArmorState * * m_armorState
0x144 int m_armorStateSizeCheck
0x148 int * m_armorStateArraySize
0x14c HashMap<HPrim_*,cdc::OriginalHPrimDataStruct> * m_originalHPrimDataHashMap
0x150 int m_vulnerableTime
0x154 int m_vulnerableDuration
0x158 ulong64 m_netVulnerableTime
0x160 uint m_netVulnerableDuration
0x164 HashMap<Instance_*,cdc::Array<cdc::DamageArrayData>_> m_activeDamageMap
0x178 Array<cdc::DamageData> m_damageDataQueue
0x184 Array<Instance_*> m_nullDamageSources
0x190 Array<cdc::DamageArrayData> m_damageNoKillArray
0x19c uint m_nCurrentHealthState
0x1a0 uint m_nPendingHealthState
0x1a4 uint m_nHealthStateBeforeRegen
0x1a8 uint m_healthStateChangeCoolDownTimer
0x1ac uint m_lastPostDeathTime
0x1b0 uint m_regenDelayTimer
0x1b4 uint m_PrevRegenTimeMS
0x1b8 float m_regenHPremainder
0x1bc _func___cdecl_void_Instance_ptr * m_processCallback
0x1c0 _func___cdecl_bool_Instance_ptr_DamageCallbackData_ptr * m_preDamageCallback
0x1c4 _func___cdecl_void_Instance_ptr_DamageCallbackData_ptr * m_postDamageCallback
0x1c8 int m_numHitsByArrow
0x1d0 DamageDealer[3] m_damageDealers
0x2f0 int m_numDamageDealers
0x2f8 InstanceHandle m_defaultBlameInstance
0x300 bool:1 m_bUseDefaultBlameInstance
0x300 bool:1 m_hasStartedToRegen
0x300 bool:1 m_bHealthStateClamped
0x300 bool:1 m_healthChangedNotificationSent
0x300 bool:1 m_postDeathHasExecuted
```

### InputSystem

struct, size 0xB0

```
0x0 uint m_numButtons
0x4 uint m_numAxis
0x8 InputDevice * m_pDevice
0xc bool m_bRequestFullState
0x10 Button * m_pButtons
0x14 Axis * m_pAxis
0x20 Matrix m_cameraFilterMatrix
0x60 Vector3 m_primaryWorldAxis
0x70 Vector3 m_secondaryWorldAxis
0x80 Vector3 m_horizonWorldAxis
0x90 bool m_useWorldAxisMapping
0x94 InputActionMapper * m_pActionMapper
0x98 uint m_timeStamp
0x9c uint m_timeStampPrevious
0xa0 ulong64 m_lastUpdateTime
0xa8 uint[2] m_savedTimeStamps
```

### Instance

struct, size 0xC0

```
0x0 Vector3 position
0x10 Vector3 oldPosition
0x20 Euler reversedEulerRotation
0x30 Euler oldReversedEulerRotation
0x40 Object * object
0x44 int introUniqueID
0x48 int instanceID
0x50 ulong64 m_componentID
0x58 float m_triggerZOffset
0x5c short introNum
0x5e InstanceFlags m_flags
0x60 Instance * owner
0x64 void * data
0x68 Instance * parent
0x6c void * InstanceState
0x70 ActionGraphInstance * ActionGraphList
0x74 GCPtr<NsInstance> m_scriptObject
0x78 ulong64 iWindMask
0x80 NetObjectHandle m_netHandle
0x88 ISceneEntity * m_pEntity
0x8c ArrayMap<int,cdc::ISavableComponent_*> m_componentList
0x98 SplineComponent * m_splineComponent
0x9c PortableComponent * m_portableComponent
0xa0 ModifiableComponent * m_modifiableComponent
0xa4 BallisticComponent * m_ballisticComponent
0xa8 UserDataComponent * m_userDataComponent
0xac MarkupComponent * m_markupComponent
0xb0 SoftBodyComponent * m_softBodyComponent
0xb4 GameFlagComponent * m_gameFlagComponent
0xb8 ISavableComponent * m_gameComponent
```

### InstanceBirthParams

struct, size 0x50

```
0x0 Instance * parentInstance
0x4 Object * object
0x8 Intro * intro
0xc IntroData * introData
0x10 NetBirthParams * netBirthParams
0x14 short initEffects
0x18 char * sectionName
0x1c Vector3 * positionOverride
0x20 Euler * reversedEulerOverride
0x24 short modelNumOverride
0x28 int uniqueIDOverride
0x2c ComponentTypes * componentsOverride
0x30 int familyOverride
0x34 StreamUnit * streamUnit
0x38 int streamUnitID
0x3c int birthUnitID
0x40 SavedIntro * savedIntro
0x44 SavedIntroWithIntro * savedIntroWithIntro
0x48 GCPtr<NsInstance> scriptObject
0x4c uchar:1 isUOSection
0x4c uchar:1 noActionGraph
0x4c uchar:1 forceIntroduction
0x4c uchar:1 createScript
0x4c uchar:1 deletedOnRestore
0x4c uchar:3 pad
```

### InstanceManager

struct, size 0x98650

```
0x0 HashMap<int,Instance_*> gInstanceIntroUniqueIDHashMap
0x20 DataArray<Instance,3000> g_instanceArray
0x98640 int nextInstanceID
```

### InstinctManager

struct, size 0x48

```
0x0 Player * m_player
0x4 SurvivalInstinctComponent * m_closestComp
0x8 uint m_pulseTimer
0xc uint m_updateTimer
0x10 bool m_enabled
0x11 bool m_dirty
0x18 ObjectDeathListener m_listener
```

### Intro

struct, size 0xF0

```
0x0 Euler reversedEulerRotation
0x10 Vector3 position
0x20 Euler dummy1
0x30 Vector3 dummy2
0x40 Vector3 scale
0x50 ushort objectID
0x52 ushort intronum
0x54 char * m_pDebugName
0x58 uint UniqueID
0x5c float maxRad
0x60 ushort m_startAnimation
0x62 bool:1 m_placeInExteriorCell
0x62 bool:1 playToFlag
0x62 bool:1 useClip
0x62 bool:1 forceForward
0x62 bool:1 forceBackward
0x62 bool:1 m_waitLevelStart
0x62 bool:1 m_positionChanged
0x62 schar:1 __bitfieldpadding12
0x63 schar __alignment_padding19_0
0x64 uint:4 splineplaymode
0x64 int:28 __bitfieldpadding19
0x68 MultiSpline * multiSpline
0x6c short startFrame
0x6e short endFrame
0x70 bool m_isReflection
0x71 bool m_isCutsceneReflection
0x74 uint m_markerInstanceID
0x78 uint m_reflectionMarker
0x7c introTemplateData templateData
0xb0 uint m_scriptTypeID
0xb4 void * m_scriptIntroData
0xb8 uint m_streamLayer
0xbc IMFRef * m_pParentImfRef
0xc0 bool m_useParentImfLOD
0xc4 int m_fxOverride
0xc8 fxliboverride * m_fxliboverride_dynamicitem
0xcc uint m_introDepCount
0xd0 UnitIntro * m_IntroDeps
0xe0 Vector3 m_newPosition
```

### IntroData

struct, size 0x4

```
0x0 int type
0x4 int[0] data
```

### InventoryComponent

struct, size 0xA8

```
0x10 Instance * m_pOwnerInstance
0x14 InventoryComponent * m_pDtpData
0x18 int m_initState
0x1c bool m_cycleUIChosenDisabled
0x20 HashMap<int,Item> m_items
0x34 HashMap<cdc::GlobalEnum,unsigned_short> m_ammoBank
0x48 HashMap<cdc::GlobalEnum,unsigned_short> m_maxAmmoBank
0x5c List<LootInfo_*> m_lootDataQueue
0x60 bool m_UIInitMessageSent
0x64 int m_currentItem
0x68 int m_savedItem
0x6c int m_UIChosenWeapon
0x70 int m_lastUIChosenWeapon
0x74 GlobalEnum m_currentAmmo
0x78 ulong64[4] m_equipResources
0x98 InventoryStateEnum m_currentInventoryState
0x9c InventoryStateEnum m_saveInventoryState
0xa0 InventoryStateEnum m_saveForCinematicInventoryState
0xa4 uint m_prevAmmoCycleKaintime
```

### InventoryType

enum

```
InventoryType_Gun=0
InventoryType_Machinegun=1
InventoryType_Pistol=2
InventoryType_MeleeWeapon=3
InventoryType_ThrownWeapon=4
InventoryType_Grapple=5
InventoryType_Lighter=6
InventoryType_Firestarter=7
InventoryType_Torch=8
InventoryType_AudioControl=9
InventoryType_CameraBoneRig=10
InventoryType_PrototypePendingCode=11
InventoryType_Rope=12
InventoryType_Ascender=13
InventoryType_Bow=14
InventoryType_Food=15
InventoryType_GrenadeLauncher=16
InventoryType_Radio=17
InventoryType_TurretGun=18
InventoryType_RestoreSaved=19
InventoryType_MultiplayerSpecial=20
InventoryType_MultiplayerPowerWeapon=21
InventoryType_Defibrilator=22
InventoryType_CombatProxy=23
InventoryType_MaterialContainer=24
InventoryType_BackAttachment=25
InventoryType_Outfit=26
InventoryType_AmmoContainer=27
InventoryType_Max=28
InventoryType_None=4294967295
```

### LoginTicketManager

struct, size 0x18

```
0x0 Array<LoginTicket_*> m_freeLoginTickets
0xc Array<LoginTicket_*> m_usedLoginTickets
```

### MainTracker

struct, size 0x4C

```
0x0 StateBase *[10] m_states
0x28 MainState m_mainState
0x2c MainState m_previousState
0x30 int m_done
0x34 bool m_clearSave
0x35 bool m_checkMemCardNoCard
0x36 bool m_checkMemCardFull
0x37 bool m_checkLevelComplete
0x38 bool m_stateTransitionRequested
0x39 bool m_MPstateTransitionRequested
0x3c ObjectTracker * otr_globalMultiplayerLoadouts
0x40 bool m_MovieExitQueue
0x44 MainMenuStartupSequence m_MovieExitReason
0x48 LogoutReason m_MovieExitLogoutReason
```

### MapManager

struct, size 0x738

```
0x0 Player * m_player
0x4 IScaleformMovieInstance * m_mapMovieInst
0x8 int m_markerID
0xc char * m_mapFunctionPath
0x10 char * m_fasttravelFunctionPath
0x14 MapMode m_mode
0x18 GFxValue m_cursorSpeed
0x28 Handle<cdc::SoundOwner> m_cursorMoveSound
0x2c uint m_numMapUnits
0x30 MapUnitData[150] m_mapUnitData
```

### NativePlayer

struct, size 0x14

```
0x0 AnimTarget * mTarget
0x4 float mLastHitAngle
0x8 uint mAttachSeg
0xc int mHPoleSwingPhase
0x10 bool mHPoleAttachIntoSwing
```

### NetBirthParams

struct, size 0x10

```
0x0 NetObjectHandle m_netHandle
0x8 schar m_netBirthFlags
```

### NetPlayer

struct, size 0x3420

```
0x2eb0 PositionUpdateType m_PositionUpdateType
0x2eb4 PositionUpdateType m_PositionUpdateTypePrev
0x2eb8 bool m_bPositionUpdateAllowedOld
0x2eb9 bool m_bRotationUpdateAllowedOld
0x2eba bool m_bPlayerIsAllowedToRespawn
0x2ec0 Vector3 m_vRespawnPosition
0x2ed0 Euler m_eRespawnRotation
0x2ee0 int m_iRespawnStreamUnitID
0x2ee4 bool m_bOnUpdateSetupCompleted
0x2ee8 ReviveListener * m_reviveListener
0x2eec ReviveCompleteListener * m_reviveCompleteListener
0x2ef0 ReviveData m_reviveData
0x2f08 CapturePointListener * m_capturePointListener
0x2f0c SpawnInactivityListener *[3] m_spawnInactivityListener
0x2f18 bool m_bPlayerIsRequestingInteraction
0x2f1c List<unsigned_short> m_transitionList
0x2f20 bool m_bTraitsChanged
0x2f21 bool m_killedLastKiller
0x2f28 NetObjectHandle m_lastKillBlameNetPlayerInfoHandle
0x2f30 DamageType m_lastKillDamageType
0x2f34 bool m_bRespawnRequestedByPlayer
0x2f38 NetObjectHandle m_spawnOnFriendHandle
0x2f40 NetPlayerInfo * m_pNetPlayerInfo
0x2f44 uint m_lastSurvivorStartingTime
0x2f48 MoveGoal_Controlled_x_DS m_dsMoveGoal_Controlled_x
0x2f94 MoveGoal_Controlled_y_DS m_dsMoveGoal_Controlled_y
0x2fe0 MoveGoal_Controlled_z_DS m_dsMoveGoal_Controlled_z
0x302c MoveActual_Total_Speed_DS m_dsMoveActual_Total_Speed
0x3074 NetPlayerStateControl m_dsStateControlPrimary
0x30a4 NetPlayerStateControl m_dsStateControlSecondary
0x30d4 NetPlayerMarkupT m_dsMarkupT
0x30e8 NetPlayerMarkupID m_dsMarkupID
0x3110 NetPlayerMarkupTargetID m_dsTargetMarkupID
0x3138 NetPlayerPotentialJumpTargetID m_dsPotentialJumpTargetMarkupID
0x3158 NetPlayerCoverTargetID m_dsCoverTargetMarkupID
0x3178 NetPlayerInteractionProfile m_dsInteractionProfile
0x3198 NetPlayerHandle m_dsLastHealerOnInjured
0x31b0 NetPlayerHandle m_dsInjuredOnHealer
0x31c8 NetInstanceHandle m_dsMeleeVictimHandle
0x31e0 NetPlayerCurrentUnit m_dsCurrentUnit
0x31f4 NetPlayerInSight m_dsInSight
0x3220 NetPlayerAnimGraphRTValues m_dsAnimGraphRTValues
0x3234 NetPlayerCombatStatus m_dsCombatStatus
0x3248 CameraInputYawRotation_DS m_dsCameraInputYawRotation
0x3290 CameraWorldPitch_DS m_dsCameraWorldPitch
0x32d8 CameraAimPitch_DS m_dsCameraAimPitch
0x3320 NetCameraRotatedAim m_dsCameraRotatedAim
0x3334 NetPlayerCover m_dsCover
0x3348 NetPlayerTraits m_persistentTraits
0x3368 NetPlayerTraits m_transientTraits
0x3388 NetMeleeMove m_meleeMove
0x33a8 NetMeleeStruggle m_meleeStruggle
0x33bc NetUIInfo m_uiInfo
0x33d0 NetSpawnOnFriend m_dsSpawnOnFriend
0x33e8 NetPlayerCapturePointInfo m_dsCapturePointInfo
0x3400 NetPlayerInfoID m_dsNetPlayerInfoID
```

### NsInstance

struct, size 0x24

```
0x20 Instance * m_instance
```

### NtSpawnList

struct, size 0x4

```
0x0 uint m_SpawnListID
```

### Object

struct, size 0x68

```
0x0 ObjectBaseData * objectDTPData
0x4 ObjectEffectFXA * effectList
0x8 FXLib * effectData
0xc int uniqueID
0x10 IKBlendspaceManager * ikBlendManager
0x14 BoneSet * * boneSets
0x18 ushort maxNumBSRanges
0x1c int OBSOLETE_oflags
0x20 int OBSOLETE_oflags2
0x24 uint guiID
0x28 int functionTableID
0x2c short numAnimBlends
0x2e short numModels
0x30 short numAnims
0x32 short numAnimPatterns
0x34 Model * * modelList
0x38 AnimWithEffect * animList
0x3c int removeDist
0x40 int vvRemoveDist
0x44 ObjectBase * baseData
0x48 void * data
0x4c char * name
0x50 SoftAccessory * m_SAList
0x54 short sectionA
0x56 short sectionB
0x58 short sectionC
0x5a short numberOfEffects
0x5c int lod1Dist
0x60 int lod2Dist
0x64 schar lod1Model
0x65 schar lod2Model
0x66 short m_trackerID
```

### ObjectTracker

struct, size 0x18

```
0x0 ResolveObject * resolveObj
0x4 char * objectName
0x8 Object * object
0xc int objectID
0x10 short objectStatus
0x14 int resolveRefcount
```

### PCInputActionHandler

struct, size 0x4

```
0x0 List<unsigned_int> m_actionList
```

### Player

struct, size 0x3170

```
0x5c AnimGraphData * m_animGraphData
0x60 int m_modeFlags
0x64 int m_controlFlag
0x68 bool[4] m_bCriticalSection
0x6c bool bSmoothRide
0x70 SmoothRideState smoothRideState
0x90 FootPlantState footPlantState
0xd0 ForceManager m_forceManager
0x350 EnumHurdleOutcome HurdleOutcome
0x354 bool bVisionModeAllowed
0x355 bool bVisionModeAutoPing
0x356 bool bVisionModeRemainOn
0x357 bool bLandingCausesDeath
0x358 int jumpCombos
0x35c bool bBoredIdleAllowed
0x360 int torsoTwistMode
0x364 int RotationSegment
0x370 Vector3 iVelocity
0x380 Vector3 worldMomentum
0x390 float worldMomentumFriction
0x394 uint m_rotationTimeStamp
0x3a0 Euler m_rotationPrior
0x3b0 Euler[8] m_rotationChange
0x430 Euler m_rotationTrack
0x440 uint m_positionTimeStamp
0x450 Vector3 m_positionPrior
0x460 Vector3[8] m_positionChange
0x4e0 Vector3 m_positionTrack
0x4f0 Vector3 m_positionInitial
0x500 float m_statDistanceCounter
0x510 Vector3[8] m_desiredMovementPrev
0x590 Vector3[8] m_desiredMovement
0x610 Vector3 m_jumpLandingMovement
0x620 bool m_bUsingAnimGraph
0x630 RunningAverage<cdc::Vector3,15> m_runningAvgVelocity
0x750 RunningAverage<cdc::Vector3,2> m_runningAvgRNodeVelocity
0x7a0 float Bearing
0x7a4 float LastBearing
0x7a8 float steeringVelocity
0x7ac float steeringLockRotation
0x7b0 float steeringDestRotation
0x7b4 bool m_bKeepCurrentInputFilterValues
0x7c0 Matrix m_inputFilterTransform
0x800 float m_inputFilterCamLagZ
0x804 InputFilterLockCancelTypes m_inputFilterLockCancelType
0x808 float m_inputFilterLockCancelParameter
0x80c float m_inputFilterLockCancelRefValue1
0x810 float m_inputFilterLockCancelRefValue2
0x820 SensoryData Senses
0xb90 BaseInstanceRefWithSegment attachedPlatform
0xba0 bool attachedPlatformTranslationOnly
0xba1 bool attachedPlatformStandingUpon
0xba2 bool attachedPlatformPlusProxyCollision
0xba3 bool m_bUseCineOverrideAnimTransitionOut
0xba4 float m_fCineOverrideAnimTransitionInterpTime
0xba8 float m_fCineOverrideAnimTransitionStartTime
0xbac CombatSensoryData CombatSenses
0xbb8 SenseTarget ForcedTarget
0xbd8 schar iCombatLockMode
0xbe0 InstanceRef m_hAccAimVictim
0xbe8 float fAccAimDist
0xbec float fAccAimDistFromCamera
0xbf0 int iAccAimVictimHPrim
0xc00 Vector3 vAccAimPoint
0xc10 InstanceRef m_hAccAimShotSpotVictim
0xc18 int iAccAimVShotSpotictimHPrim
0xc1c float fHolsterTimer
0xc20 float fCombatLockTimer
0xc30 Vector2 vCombatFlick
0xc40 Instance * pLastAttackingWeapon
0xc44 float dualCombatLayerWeight
0xc48 float fBowChargeTime
0xc4c float fBowDestabilizeTime
0xc50 float fBowDestabilizeFramesRemaining
0xc58 SavedHostedGraphOptimization[17] m_savedHostedGraphData
0xdf0 InputHistoryTracker m_inputHistoryTracker
0xdf8 AnalogStickData m_rstickData
0xe1c uint uHealEffect
0xe20 float fHealTimer
0xe24 uint m_lastWallCrawlTime
0xe30 Vector3 wallJumpNormal
0xe40 Vector3 wallJumpPoint
0xe50 Vector3 slopeNormal
0xe60 Vector3 floorNormal
0xe70 float m_slipSlope
0xe74 CheckPoint checkPoint
0xefc float idleTime
0xf00 idleanim * currentIdle
0xf04 idleanim * lastIdle
0xf08 float lastIdleTime
0xf0c float fallZ
0xf10 float fallZMarkupOffset
0xf14 float fallMomentumMult
0xf18 float apexZ
0xf20 Vector3 attachedMovement
0xf30 Vector3 attachedLocalPoint
0xf40 MessageQueue m_inputQueue
0xf48 MessageQueue m_eventQueue
0xf50 uint passedMask
0xf60 Vector3 extraRot
0xf70 int effectsFlags
0xf74 float effectsFadeSource
0xf78 float effectsFadeDest
0xf7c float effectsFadeStep
0xf80 float effectsFadeSteps
0xf84 int m_fxOverrideMode
0xf88 float targettedJumpTimer
0xf8c float fInvStateTimer
0xf90 float fInvStateTimerOriginalValue
0xf94 ushort fInvStateTimerSymbolID
0xf98 float fIndModeTimer
0xf9c float fKillTimer
0xfa0 float fTargetFlickTimer
0xfa4 float fTargetSlowFlickTimer
0xfa8 float combatRecoilTimer
0xfac float combatWindupTimer
0xfb0 float fArmBoneSetInterpTimer
0xfb4 float fPrimaryTargetChangeInterpTimer
0xfb8 float fSecondaryTargetChangeInterpTimer
0xfbc float fLockOverrideTimer
0xfc0 float fInvalidTargetTimer
0xfc4 float aimIKDelayTimer
0xfc8 int miAnimTableProc1Idx
0xfcc int miAnimBlendIdx
0xfd0 Object * mpAnimBlendHostObj
0xfd4 float fArmBoneSetInterpPeriod
0xfd8 float fDualCombatInterpPeriod
0xfdc bool bEnableCombatProc
0xfdd bool bLookAtTarget
0xfe0 float lookAtAngleCurrent
0xfe4 float lookAtAngleDesired
0xff0 Vector3 LookAtTargetPos
0x1000 float mLookAtHysteresis
0x1004 bool bOneHandedCombat
0x1005 bool bUseLeftGunWhenMirrored
0x1006 bool bDodgingManeuver
0x1008 Repulsor * m_pPlannerRepulsor
0x100c AreaHandle[7] m_closestAreasToPlayer
0x1050 Vector3 LastFacingTargetPos
0x1060 Vector3 LastCameraAimTargetPos
0x1070 MarkUpBox * attachedMarkup
0x1078 ulong64 attachedMarkupInstanceCID
0x1080 evCollideForceData m_CachedCollideForceData
0x10c4 uint m_negativeResponseTimeStamp
0x10d0 Vector3 m_storedVelocity
0x10e0 Vector3 puppetMoveToPoint
0x10f0 Vector3 puppetRotToPoint
0x1100 float alarmTable
0x1104 float terminator
0x1108 float distSqFromTtoR
0x110c bool didEmergencyClothResetThisFrame
0x110d bool bDoClothIndexDelayedRequest
0x1110 int iClothIndexDesired
0x1114 int iClothIndexBeforeRequest
0x1118 MarkUpBox * currentWaterMarkup
0x111c Instance * currentWaterVolume
0x1120 float currentWaterZ
0x1124 float swimTargetSpeed
0x1128 float swimActualSpeed
0x112c uint miWaterStatus
0x1130 evPhysicsSwimData msSwimData
0x1170 float breath
0x1174 bool cameraPitchPlayerFollow
0x1178 float cameraPitchAtLastPlayerPitchLock
0x117c float swimPitchRate
0x1180 float swimPitchTarget
0x1184 float swimPitchDiff
0x1188 float m_pitchAdjustCollision
0x1190 Vector3 lastCollisionOffset
0x11a0 Vector3 m_aveProxyNormal
0x11b0 Vector3 m_smoothedProxyShift
0x11c0 Vector3[20] m_wallDeflectInputs
0x1300 int m_numWallDeflectInputs
0x1310 Vector3 m_wallDeflectCalculatedMin
0x1320 Vector3 m_wallDeflectCalculatedMax
0x1330 uint m_wallDeflectCalculatedTime
0x1340 RunningAverage<cdc::Vector3,15> m_wallDeflectCalculatedAvgAvg
0x1460 Vector3 m_wallDeflectSmoothedDesiredDir
0x1470 bool m_wallDeflectSmoothedDirValid
0x1474 float autoFaceZ
0x1478 int currentAttackID
0x1480 MarkupDetectionOutput jumpTarget
0x1630 EnumJumpMode nextJumpTargetMode
0x1634 MarkupDetectionParams * nextJumpTargetParams
0x1640 MarkupDetectionOutput potentialJumpTarget
0x17f0 EnumJumpMode nextPotentialJumpTargetMode
0x17f4 MarkupDetectionParams * nextPotentialJumpTargetParams
0x1800 MarkupDetectionOutput coverTarget
0x19b0 EnumJumpMode nextCoverTargetMode
0x19b4 MarkupDetectionParams * nextCoverTargetParams
0x19b8 int timeExitingCover
0x19bc int timeExitingWallTilt
0x19c0 RunningAverage<cdc::Vector3,3> m_averageCoverTargetPosRight
0x1a20 RunningAverage<cdc::Vector3,3> m_averageCoverTargetPosLeft
0x1a80 MarkupDetectionOutput rescueMarkupTarget
0x1c30 MarkupDetectionParams * rescueMarkupTargetParams
0x1c34 int rescueMarkupTargetFoundTime
0x1c38 InstanceHandle m_GrappleAttachInstanceHandle
0x1c40 InstanceHandle m_ropeProjectileInstanceHandle
0x1c48 JumpVelocity m_jumpVelData
0x1c68 bool m_bSuppressMarkupAttachMessage
0x1c6c float attachedMarkupT
0x1c70 Vector3 attachedMarkupPos
0x1c80 Vector3 attachedMarkupDirection
0x1c90 Vector3 attachedMarkupNormal
0x1ca0 uint attachedMarkupMaterialTypeHands
0x1ca4 uint attachedMarkupMaterialTypeFeet
0x1ca8 uint attachedMarkupOverride
0x1cac float attachedMarkupZRotOffset
0x1cb0 Vector3 attachedMarkupOffset
0x1cc0 Vector3 attachedMarkupJointOffset
0x1cd0 Vector3 attachedMarkupTargetPos
0x1ce0 float attachedMarkupTargetDir
0x1cf0 MarkupDetectionOutput attachedMarkupJumpTarget
0x1ea0 MarkUpBox * lastAttachedMarkup
0x1ea4 float lastAttachedMarkupT
0x1ea8 MarkUpBox * altAttachedMarkup
0x1eac float altAttachedMarkupT
0x1eb0 Vector3 markupDetachTargetPoint
0x1ec0 void * m_movementMarkUpID
0x1ec4 void * m_waterMarkUpID
0x1ec8 void * m_edgeDetMarkUpID
0x1ecc ANIM_DIR miAnimDir
0x1ed0 HangType miHangType
0x1ed4 HangType miHangTypePrior
0x1ed8 PullupSurface miPullupSurface
0x1edc bool mbPullupSurfaceIsSlopeSlide
0x1edd bool mbUseFlairMove
0x1ede bool mbPullingUp
0x1ee0 DetachOutcome detachOutcome
0x1ee4 AttachStateEnum attachState
0x1ee8 schar auxMode
0x1eec uint iEnvironmentalContextBitfield
0x1ef0 Instance * vehicle
0x1ef4 Instance * lastVehicleUsed
0x1ef8 Instance * ammobox
0x1efc RNodeController * m_pRNodeController
0x1f00 float m_RNodeOffsetZ
0x1f04 bool m_bLimbLockRelocateBreaksLocks
0x1f08 GenericLimbLockController * m_pFootLockControllerLeft
0x1f0c GenericLimbLockController * m_pFootLockControllerRight
0x1f10 GenericLimbLockController * m_pHandLockControllerLeft
0x1f14 GenericLimbLockController * m_pHandLockControllerRight
0x1f18 int m_numLimbLockControllers
0x1f1c GenericLimbLockController * * m_ppLimbLockController
0x1f20 FootSupportEnum currentSupportFoot
0x1f24 bool m_bBlockVO
0x1f25 bool m_flairInCombat
0x1f28 int m_flairScore
0x1f2c float m_flairTimer
0x1f30 int m_flairLastVO
0x1f34 int miTransferTime
0x1f40 PositionLagData m_posLag
0x2150 bool bNoScreenZBias
0x2151 bool bUseScreenZBiasWithoutMarkup
0x2154 float fZBiasValue
0x2160 PlayerHoldInfo holdInfo
0x2190 float fPropertyEventTimer
0x2194 float fHelplessTimer
0x2198 bool bIsHelpless
0x2199 bool isStuckToGround
0x219a bool isAirBraking
0x219b bool isSlopeSliding
0x219c bool isOnStairs
0x219d bool isOnFlooring
0x219e bool enableDeathScream
0x219f bool isInDeathScream
0x21a0 bool isDead
0x21a1 bool bIsParrying
0x21a4 SlopeType onSlopeType
0x21a8 float m_gravityProbeLowerOffsetOverride
0x21b0 HPoleInfo prevHPoleInfo
0x21f0 Vector3 fpsCombatVel
0x2200 float fCachedStickDir
0x2204 float fCachedStickMag
0x2210 Vector3 vLastVelInAir
0x2220 Vector3 vAnimTargetPos
0x2230 Quat qAnimTargetRot
0x2240 float m_pushPullStrengthMult
0x2244 EnumPlayerMoveSet m_MoveSet
0x2248 InstanceHandle m_PrototypeHunted
0x2250 uint m_PrototypeHuntedLastUpdate
0x2260 Vector3 m_prototypeLastJumpLocation
0x2270 Euler m_prototypeLastJumpOrientation
0x2280 InstanceHandle m_prototypePickaxePortable
0x2288 float m_groundSpeedMultiplier
0x2290 RopeHelper m_ropeHelper
0x22e0 SpectatorModeData m_spectatorModeData
0x22f0 RespawnFadeInData m_respawnFadeInData
0x2300 bool m_inRoll
0x2301 bool m_bEligibleForRespawn
0x2304 float m_lastStunAttackTime
0x2308 bool m_bAnimOptiLastFrameAttachedToMarkup
0x2309 bool m_bUpdateForStateControlChange
0x230c Instance * m_pPlayerInstance
0x2310 InventoryComponent * m_pInventory
0x2314 CombatManager * m_pCombatManager
0x2318 AimController * m_pAimController
0x231c Engagement * m_pEngagement
0x2320 PlayerFaceOverlay * m_pFaceOverlay
0x2324 PlayerStateControl * m_pStateControl
0x2328 CSenseManager * m_pSenseManager
0x232c SlewingState * m_pSlewingState
0x2330 PlayerControl * m_pPlayerControl
0x2334 FilteredInput * m_pFilteredInput
0x2338 UniversalController * m_pUniversalController
0x233c InstinctManager * m_pInstinctManager
0x2340 PlayerStats * m_pPlayerStats
0x2344 CoverState m_playerCover
0x2350 PlayerInjuryController * m_pInjuryController
0x2354 PlayerExperience m_experience
0x2d9c Adrenaline m_adrenaline
0x2db8 float m_fThreatMult
0x2dbc bool m_bThreatMultDirty
0x2dc0 ScreenID m_viewportID
0x2dc4 PlayerNetworkLocation m_location
0x2dc8 bool m_bUseAnimGraphHostInstance
0x2dd0 InstanceHandle m_AnimGraphHostInstance
0x2dd8 bool m_bUseScriptedHeadLookAtTarget
0x2de0 InstanceHandle m_ScriptedHeadLookAtTarget
0x2de8 float m_fScriptedHeadLookAtTarget_RangeDistance
0x2dec float m_fScriptedHeadLookAtTarget_RangeAngleDegsFromFacing
0x2df0 ModelBoneOrMarkerReferenceWithContext m_ScriptedHeadLookAtTargetMarkerData
0x2df4 Instance * m_pAnimOverlayHostInstance
0x2df8 InstanceHandle m_animGraphGHOSTInstance
0x2e00 EnumOrientationType m_orientationLogicalMode
0x2e10 Matrix m_orientationLogicalLastSet
0x2e50 bool m_orientationLogicalInterpolatingIs
0x2e54 int m_orientationLogicalFrameLast
0x2e60 Vector3 m_swimPlayerVelRequested
0x2e70 bool m_swimOverrideWaterVolumeScaleSpeed
0x2e71 bool m_swimScaleEnabled
0x2e80 PlayerPhysics m_physics
0x2f40 PlayerSteering m_steering
0x30d0 PlayerAwareness * m_pAwareness
0x30d8 InteractInfo m_interactInfo
0x3100 Array<AdvertiseInfo> m_advertiseInfoArray
0x310c float m_lastOpacity
0x3110 Vector3 m_respawnPosition
0x3120 NetPlayer * m_cachedNetPlayer
0x3130 ValidPositionStorage m_validPositionStorage
0x3160 PlayerCineID m_playerCineID
0x3164 PlayerCineFXID m_playerCineFXID
0x3168 float m_TimeMultSinceLastUpdate
0x316c Instance * m_pHairInstance
```

### PlayerControl

struct, size 0xC

```
0x0 bool m_bEnabled
0x4 int m_controllerID
0x8 Instance * m_pPlayerInstance
```

### PlayerInfo

struct, size 0x4A0

```
0x4 int m_resetUnitID
0x8 int m_resetObjectID
0x10 Vector3 m_resetPos
0x20 Euler m_resetRot
0x30 int m_objectIDOverride
0x34 NetPlayerInfo * m_pNetPlayerInfo
0x38 Player * m_pLocalPlayer
0x3c bool m_bOwnerLocal
0x3d schar m_netPlayerInfoID
0x3e schar m_loginStationPlayerID
0x40 RakNetGUID m_loginStationID
0x50 schar m_localPlayerIndex
0x54 PlayerPersistentData m_gameData
0x270 PlayerProfile * m_pProfile
0x274 CSteamID m_userUid
0x27c char[193] m_sUserName
0x33d char[256] m_sMachineName
0x440 HashMap<unsigned_int,INoticeableActionStorage::NoticeableActionProgress> m_noticeableActionsProgress
0x454 List<INoticeableActionStorage::ActionInfo>[17] m_actionCache
```

### PlayerInfoManager

struct, size 0x30

```
0x0 Array<PlayerInfo_*> m_remotePlayerInfos
0xc Array<PlayerInfo_*> m_localPlayerInfos
0x18 Array<PlayerInfo_*> m_freePlayerInfos
0x24 Array<PlayerInfo_*> m_pendingPlayerInfos
```

### PlayerInjuryController

struct, size 0xC

```
0x0 Instance * m_pPlayerInstance
0x4 EventListener * m_pPlayerInjuryEventListenter
0x8 EventListener * m_pPlayerInjuryHitReactEventListener
```

### PlayerManager

struct, size 0x10

```
0x0 Array<Player_*> m_playerArray
0xc int m_currentControllerID
```

### PlayerProp

struct, size 0x323C

```
0x0 data data_item
0x8 int playerVersion
0xc void * AnimTable
0x10 general_attributes General
0x6c event_broadcast_attributes EventBroadcastAttributes
0x78 HealthComponent * healthComponent_list
0x7c SensibleComponent SensibleTuneData
0x120 InteractComponent InteractTuneData
0x154 FXComponent FXComponentData
0x160 PingToolComponent PingToolTuneData
0x178 FlammableComponent FlammableTuneData
0x1f4 AsymmetricSurvivalInstinctComponent ASymmetricSurvivalTuneData
0x240 SeeThroughComponent SeeThroughMPTuneData
0x24c health_tune_data HealthTuneData
0x2d4 sound_tune_data SoundTuneData
0x2dc multiplayer_sound MultiplayerSoundData
0x2ec swim_tune_data SwimTuneData
0x3ac bone_tune_data BoneTuneData
0x470 tune_data TuneData
0x4bc combat_tune_data CombatTuneData
0x5d0 reticle_tune_data CombatReticle
0x5f4 sense_system SenseSystemTuneData
0x61c ground_move_tune_data GroundMoveTuneData
0x75c PlayerMarkupTuneDataTable playerMarkupTuneDataTable
0x7a4 LimbLockSet mLimbLockSet
0x7ac LimbLockGroup * mLimbLockSetsList
0x7b0 uint miNumLimbLockSets
0x7b4 EdgeDeflectionData EdgeDeflection
0x7c0 CelebrationData celebrationData
0x7d8 controls_data controls_data_item
0x7ec rope_tune_data Rope
0x864 ledge_tune_data Ledge
0x8a8 wall_hug_tune_data WallHug
0x8d0 hpole_tune_data HPole
0x900 ladder_tune_data Ladder
0x940 wallvertpole_tune_data WallVPole
0x954 vertpole_tune_data VPole
0x968 pillar_tune_data Pillar
0x988 perch_tune_data Perch
0x9a8 wall_jump_tune_data WallJump
0x9dc grapple_tune_data m_grappleTuneData
0xbe4 WallCrawlTuneData WallCrawl
0xc38 HairSplineData HairSpline
0xc44 HairProfiles m_hairProfileData
0xc4c tr9_prototype_melee_tune_data TR9ProtoMeleeTuneData
0xd0c prototypeTuneData prototype
0xd94 InputTracker InputTrackerData
0xdac adrenaline_tune_data AdrenalineData
0xdc8 SteeringTuneData m_steeringData
0xdd0 SpatialAwareness m_spatialAwarenessData
0xdd8 AnimIK m_animIKData
0xde4 aim_tune_data AimTuneData
0xeac AimDataUser AimData
0xec4 CameraSwitchTuneData m_cameraSwitchTuneData
0xf00 CoverTuneData m_coverTuneData
0x100c DeathFromAboveTuneData m_deathFromAboveTuneData
0x1018 JumpEscapeTuneData m_jumpEscapeTuneData
0x1024 ProceduralAnimParams accAimProcAnimParams
0x105c look_around_tune_data LookAroundTuneData
0x1068 overlay_effects OverlayEffects
0x1088 debug_mechanic_tune_data DebugData
0x1090 hit_reaction_tune_data HitReactionTuneData
0x10b8 in_air_tune_data InAirTuneData
0x1130 markup_detection_tune_data TargetedJumpTuneData
0x1144 physics_kick_tune_data PhysicsKickTuneData
0x1168 push_pull_tune_data PushPullTuneData
0x11b4 physics_sense_tune_data PhysicsSenseTuneData
0x11d8 instinct_mode InstinctMode
0x11f8 physics_jumping_landing_tune_data PhysicsJumpingLandingTuneData
0x1208 zipline_tune_data ZipLineTuneData
0x12e8 zipline_tune_data BendyHpoleTuneData
0x13c8 idle_tune_data IdleTuneData
0x13d0 TableAnimBlend animFragmentTable
0x13d4 position_lag_tune_data PositionLagTuneData
0x1454 markup_targeting MarkupTargetingTuneData
0x147c MarkupDetectionTable MarkupDetectionMap
0x1484 BalanceBeamTuneData BalanceBeamTuneDataItem
0x15ec GymnasticsTuneData GymnasticsTuneDataItem
0x15f4 InjuryTuneData InjuryTuneDataItem
0x15f8 vehicle_tune_data Vehicle
0x1608 CameraComponent camera_tune_data
0x1950 WeaponCameraListItem fallbackWeaponCameraListItem
0x196c ProxyComponent ProxyTuneData
0x19a8 HardAccessoryComponent hard_accessory_data
0x19b0 SenseCone * pSenseCone
0x19b4 uint numSenseCones
0x19b8 SenseConeGroup * pSenseConeGroups
0x19bc uint numSenseConeGroups
0x19c0 slope_slide_tune_data SlopeSlideTuneData
0x19d0 SCAgentData * pStateControlAgent
0x19d4 uint numStateControlAgents
0x19d8 PlayerFaceOverlayData FaceOverlayData
0x19e0 CinematicData cinematics
0x1a04 NetworkCharacterData network
0x1a0c BarkComponent m_barkComponent
0x1a30 seize_tune_data * SeizeAttack_list
0x1a34 ushort m_traitForFinisher
0x1a36 ushort m_traitForFireArrow
0x1a38 WeaponFinisherRequirementsData * m_weaponFinisherRequirements_List
0x1a3c uint m_weaponFinisherRequirements_ListCount
0x1a40 uint SeizeAttack_listCount
0x1a44 CapabilitiesComponent m_capabilitiesComponentData
0x1a50 InventoryComponent m_inventoryComponentData
0x1a90 InvRequirementsSet * m_inventoryResourceSets
0x1a94 uint m_numInventoryResourceSets
0x1a98 MeleeMove * MeleeMove_list
0x1a9c uint MeleeMove_listCount
0x1aa0 AnimTargetData * AnimTargetData_list
0x1aa4 uint AnimTargetData_listCount
0x1aa8 DoubleJointProbe * DoubleJointProbe_list
0x1aac uint DoubleJointProbe_listCount
0x1ab0 animTable animTableItem
0x1ab4 targeting targeting_item
0x1ca0 idleanim[0] idleanim_list
0x1ca0 idleanim[0] idleanim_list
0x309c MantleStateTuneData MantleStateTuneData
```

### PlayerRequest

struct, size 0x80

```
0x0 bool m_bObjectLoaded
0x4 uint m_spawnAtGameTime
0x8 int m_objectID
0xc int m_streamID
0x10 int m_controllerID
0x18 NetObjectHandle m_hNetPlayer
0x20 bool m_bHasPos
0x24 GameTeam m_team
0x28 PlayerTicket m_ticket
0x30 RespawnData m_respawnData
```

### PlayerSpawnManager

struct, size 0x2C

```
0x0 Array<PlayerSpawnManager::PlayerRequest> m_pendingPlayerAddRequests
0xc Array<PlayerSpawnManager::PlayerRespawnRequest> m_pendingPlayerRespawnRequests
0x18 HashSet<Instance_*> m_introducedPlayerInstances
```

### PlayerTicket

struct, size 0x4

```
0x0 uint m_nTicketNum
```

### PlayerTrait

struct, size 0x90

```
0x0 short m_screenName
0x2 short m_screenDesc
0x4 int m_traitCategory
0x8 int m_trait
0xc int m_skillPointCost
0x10 int m_salvageCost
0x14 int m_specialCost
0x18 EnumAmmoType * m_specialType
0x1c bool m_hidden
0x1d bool m_hideIfMissingPrereqs
0x1e bool m_hideIfMissingTier
0x20 int m_sortOrder
0x24 uint m_numPrerequisites
0x28 ushort m_chainPrerequisite
0x2c ushort * m_prerequisites
0x30 ImagePath m_imagePath
0x4c int m_iconID
0x50 bool m_exemptFromUnlockAll
0x54 uint m_numNamedValues
0x58 AnimationNamedValue * m_namedValues
0x5c ActionGraphBitFlags m_drawGroupFlags
0x60 ActionGraphBitFlags m_drawGroupFlagsHide
0x64 int m_uiMarkerID
0x68 char * mpDebugName
0x6c short m_TutorialSkillsTitle
0x6e short m_TutorialSkillsText
0x70 float m_TutorialSkillsItemTimer
0x74 ImageLoader * m_TutorialSkillsItemList
0x78 uint m_TutorialSkillsItemListCount
0x7c bool m_canBeDLCUnlocked
0x80 char * m_PackID
0x84 char * m_LicenseBit
0x88 bool m_dontSaveForChapterReplay
0x8a ushort GlobalOutfits
0x8c ushort m_outfit
0x8e ushort m_outfitCampsiteViewer
```

### Priority

enum

```
AP_Highest=0
AP_Initialize=1
AP_InitClip=2
AP_Construct=3
AP_Frame=4
AP_Normal=4
AP_Load=5
AP_Count=6
```

### RespawnData

struct, size 0x50

```
0x0 CheckPoint * m_pCheckpoint
0x10 Vector3 m_vPos
0x20 Euler m_reversedEulerRotation
0x30 float m_fDelayInSeconds
0x34 int m_objectID
0x38 bool m_bLateRemovalOfOldPlayer
0x40 InstanceHandle m_hInstanceForRemoval
```

### SingleFireDataBlock

struct, size 0xD0

```
0x0 InstanceHandle weaponInst
0x8 InstanceHandle weaponOwnerInst
0x10 InstanceHandle targetInst
0x20 Vector3 vTargetPos
0x30 float fThrowSpeed
0x34 float fMinThrowSpeed
0x38 float fMaxThrowSpeed
0x3c float fThrowAngle
0x40 int iLeadTargetID
0x44 float fMaxRange
0x48 float fArcCheckRadius
0x4c float fJitterAngle
0x50 Vector3 vAimFilterAdjust
0x60 float fTargetLeadSpeedMult
0x64 float fMaxTargetLeadSpeed
0x68 int iSureHitMarkerID
0x6c float fAltDamage
0x70 int iAltDamageType
0x74 bool hasTargetPos
0x75 bool isPlacedShot
0x76 bool ignoreInvincibility
0x77 bool deferDamageEvent
0x78 bool isCelebrationShot
0x79 bool bAllowDamage
0x7a bool throwLeading
0x7c PitchModeEnum throwMode
0x80 FireSolutionData fireSolutionData
0xa0 float fWantedThrowAngle
0xa4 float fLinearDragComp
0xa8 int bulletFXPotentialCount
0xb0 InstanceHandle intendedTargetInst
0xb8 TargetingModeEnum autoShotMode
0xbc bool bTeleport
0xc0 WeaponFiringThreat * m_pFiringThreat
0xc4 WeaponFiringThreat * m_pImpactThreat
0xc8 bool bHitRopeTarget
```

### SpawnInfo

struct, size 0x4

```
0x0 uint m_SpawnListSize
0x4 ChildInfo[0] m_SpawnList
```

### SpawnPoint

struct, size 0x80

```
0x0 Vector3 localPos
0x10 Euler rotation
0x20 int navPlannerLayer
0x24 ushort:1 spawnDisabled
0x24 ushort:1 despawnEnabled
0x24 ushort:1 hidden
0x24 ushort:1 runOnWaypointSet
0x24 short:12 __bitfieldpadding4
0x28 uint spawnInputAction
0x2c uint despawnInputAction
0x30 UnitIntroID spawnForcedUseObject
0x34 ActionGraphWaypointSetID m_waypointSetID
0x38 uint m_numNamedValues
0x3c NamedValue_Set * m_namedValues
0x40 float minTimeBetweenSpawns
0x44 float minTimeBetweenSpawnLocationUses
0x48 uint nextSpawnTime
0x4c void * spawnList
0x50 int m_teamID
0x54 int m_groupID
0x58 ushort numDisabledObjects
0x5c int * disabledObjectList
0x60 ushort numCustomSpawnLocations
0x64 CustomSpawnLocation * customSpawnLocationList
0x68 uint lastLocationIndex
0x6c GameData game
0x70 InSightSensor * m_sensor
```

### StickZone

struct, size 0x50

```
0x1c bool m_enabled
0x20 int m_controller
0x24 bool m_leftStick
0x28 float m_minConeAngle
0x2c float m_maxConeAngle
0x30 float m_minDeflection
0x34 float m_maxDeflection
0x38 bool m_characterRelative
0x40 ActionGraphInstanceHandle m_instanceHandle
```

### Type

enum

```
kBool=0
kUInt8=1
kUInt16=2
kInt32=3
kUInt32=4
kFloat=5
kVector3=6
kString=7
kAnyBool=8
kAnyUInt8=9
kAnyUInt16=10
kAnyInt32=11
kAnyUInt32=12
kAnyFloat=13
kAnyVector3=14
kAnyString=15
kOther=16
kNumTypes=17
```

### Unit

struct, size 0x8

```
0x0 char * m_name
0x4 ushort m_unitID
0x6 ushort m_rootID
```

### UniversalController

struct, size 0x8530

```
0x0 _func___cdecl_void_Instance_ptr_uint_uint * m_onActionBoolCallback
0x4 _func___cdecl_void_Instance_ptr_uint_uint * m_onActionAnalogCallback
0x8 _func___cdecl_void_Instance_ptr_uint_uint * m_onActionVectorCallback
0xc Instance * m_instance
0x10 int m_inputDeviceID
0x14 EventListener * m_eventListener
0x18 bool[2][4] m_bEnabled
0x20 uint m_timeStamp
0x30 ControllerActionTracking[532] m_actionTracking
```

### VirtualMachine

struct, size 0x2C

```
0x0 AnimScriptObject * mSelf
0x4 int mSP
0x8 uint * mPC
0xc AnimDataValue * mStack
0x10 AnimDataValue * mStackBase
0x14 MethodContext * mMethodStack
0x18 int mMethodStackDepth
0x1c AnimProcessor * mAnimProcessor
0x20 void * mUserData
0x24 NativePlayer * mNativePlayer
0x28 NativeCore * mNativeCore
```

## First used in animation-camera-input.md

### AGInstancePlayAnimNode

struct, size 0x40

```
0x20 ActionGraphInstanceHandle m_AGInstanceHandle
0x30 HostedAnimation * m_anim
0x34 bool m_NPC
0x35 bool m_Player
0x36 bool m_loop
0x38 int m_keyframe
0x3c float m_elapsedTime
```

### AnimBlend

struct, size 0x24

```
0x0 char * DebugName
0x4 ushort * AnimFragments
0x8 uint AnimFragmentCount
0xc AnimBlendAnimIndex * AnimFragmentsNew
0x10 uint AnimFragmentNewCount
0x14 short PlaySpeed
0x16 schar PlayMode
0x17 schar BlendType
0x18 schar RootInterpMode
0x19 schar InterpFrames
0x1a schar StartFrame
0x1b schar InterpFramesOverride
0x1c schar AlphaTable
0x1d schar AlphaTableOut
0x1e schar RagdollSection
0x1f uchar BoneSet
0x20 bool:6 unusedFlags
0x20 bool:1 AsymmetricFromRun
0x20 bool:1 Mirror
```

### AnimComponent

struct, size 0x24

```
0x0 BlendProcessor mBlendProcessor
0x10 AnimProcessor * mAnimProcessor
0x14 int mAnimProcessorCount
0x18 Instance * mInstance
0x1c Model * mModel
0x20 FaceFxComponent * mFaceFxComponent
```

### AnimComponentV2

struct, size 0x170

```
0x0 uint mDecompressJobsInProgress
0x4 AnimGraphManager * mAnimGraphManager
0x8 AnimGraphRoot * mInstanceGraph
0xc AnimOperationalData * mAnimOperationalData
0x10 AnimPose mPose
0x1c Model * mModelData
0x20 Instance * mInstance
0x24 HashMap<cdc::Symbol,cdc::AnimDataEntry> mRTValues
0x38 Matrix * mSegMatrices
0x40 ulong64 mConditionOverrideOptionInstanceID
0x48 InstanceGraphConditionOverride * mConditionOverrideOptionDTP
0x4c AnimTransitionData mCustomOverrideTransitionData
0x60 CallbackInfo mCallbackInfo
0x68 Array<cdc::AnimComponentV2::CallbackInfo> mPassiveCallbackInfos
0x74 TransitionCallbackInfo mTransitionCallbackInfo
0x7c Array<cdc::AnimComponentV2::TransitionCallbackInfo> mPassiveTransitionCallbackInfos
0x88 FaceFxComponent * mFaceFxComponent
0x8c float mTimeScale
0x90 float m_rootTransScale
0x94 uint[18] m_goal
0xdc uint[9] m_goalChangeTime
0x100 float m_t
0x104 int mLastUpdateTraversalId
0x108 int mAnimTargetRefCount
0x10c EnumMotionType m_animGraphMotionType
0x110 EnumMotionType m_animGraphRotationType
0x114 bool:1 mRootTranslationEnabled
0x114 bool:1 mRootRotationEnabled
0x114 bool:1 mQueuingTransitions
0x114 bool:1 mFirstUpdateInFrame
0x114 bool:1 mIsUpdated
0x114 bool:1 mActive
0x114 bool:1 mDebuggingMode
0x114 bool:1 mFirstUpdate
0x115 bool:1 mbDisableInterpolation
0x115 bool:1 mbAnimTargetJustFinishedThisFrame
0x118 Array<cdc::AnimComponentV2::QueuedTransition> mQueuedTransitions
0x124 VariantCallbackData m_variantCallbackData
0x130 ArrayMap<int,cdc::AnimSyncData> m_syncDataMap
0x140 Vector3 m_outsideTranslation
0x150 Quat m_outsideRotation
0x160 List<unsigned_short_*> mDelayedAnimBoneToModelBoneRelease
```

### AnimData

struct, size 0x14

```
0x0 AnimGraphTypes type
0x4 AnimDataTypeUnion data
```

### AnimDataEntry

struct, size 0x38

```
0x0 AnimData data
0x14 _func___cdecl_AnimData_Instance_ptr_Symbol_ptr_int * evalFunc
0x18 int callbackData
0x20 NamedValue hVar
0x30 EntryType type
```

### AnimGraphRoot

struct, size 0x34

```
0x0 AnimGraphManager * m_manager
0x4 AnimStateGraph * m_graph
0x8 AnimGraphOperationalDataManager m_opDataManager
0x14 AnimGraphAllocatorBase<4096> m_allocator
0x20 schar m_index
0x21 bool m_isHostedGraph
0x22 uchar m_refCount
0x24 DestructorListItem * m_pDestructorListHead
0x28 DestructorListItem * m_pDestructorListTail
0x2c DestructorListItem * m_pDebugDestructorListHead
0x30 DestructorListItem * m_pDebugDestructorListTail
```

### AnimGraphTypes

enum

```
AnimGraphTypes_Pose=0
AnimGraphTypes_Scalar=1
AnimGraphTypes_Vector3=2
AnimGraphTypes_Matrix=3
AnimGraphTypes_BoneSet=4
AnimGraphTypes_RagdollData=5
AnimGraphTypes_IKData=6
AnimGraphTypes_Flag=7
AnimGraphTypes_Quat=8
AnimGraphTypes_IKTarget=9
```

### AnimOperationalData

struct, size 0x18

```
0x0 uchar * * m_indexTable
0x4 uint m_indexTableSize
0x8 AnimGraphOperationalDataManager * m_manager
0xc Instance * m_instance
0x10 AnimComponentV2 * m_animComp
0x14 void * m_userData
```

### AnimProcessor

struct, size 0x330

```
0x0 Vector3 mTargetPos
0x10 Quat mTargetRot
0x20 float mTargetTime
0x24 TargetMode mTargetMode
0x28 bool mReadyForNextAnim
0x2c float mStartRate
0x30 float mEndRate
0x34 AnimComponent * mAnimComponent
0x38 bool mCurrentPatternIsNative
0x3c int mCurrentPatternIndex
0x40 int mCurrentPatternId
0x44 int mCurrentBlendId
0x48 bool mMirror
0x49 uchar mIgnoreBoneParams
0x50 Vector3 mRootTrans
0x60 Quat mRootRot
0x70 G2AnimInterpInfo mInterpInfo
0x80 AnimFragmentProcessor * mSection
0x84 float * mWeights
0x88 Model * mModelData
0x8c Matrix * mSegMatrices
0x90 float mBlendValue1
0x94 float mBlendValue2
0x98 float mBlendValue3
0x9c float mLastBlendValue1
0xa0 float mLastBlendValue2
0xa4 float mLastBlendValue3
0xa8 float mLayerWeight
0xac float mLayerWeightRampSpeed
0xb0 float mLayerWeightRampTarget
0xb4 bool mHasRampAnimation
0xb8 AnimBlend mRampAnimation
0xdc BoneSet * mBoneSet
0xe0 _func___cdecl_bool_BlendCallbackParams_ptr_void_ptr * mBlendCallback
0xe4 void * mBlendCallbackData
0xe8 bool mAnimWasPlayed
0xec uint mCurrAnimRequest
0xf0 uint mLastAnimRequest
0xf4 ushort mControllerList
0xf6 ushort mDisabledControllerList
0xf8 ushort mFlags
0xfa uchar mSectionCount
0xfb uchar mSectionsAllocated
0xfc uchar mMasterSection
0xfd uchar mBlendType
0xfe uchar mLastBlendType
0xff uchar mLayerBlendMode
0x100 bool mClearBeforeUpdate
0x104 Anim[16] mAnimQueue
0x2d0 Vector3[2] mVectorVar
0x2f0 float[4] mFloatVar
0x300 bool[4] mBoolVar
0x304 int mFrontIndex
0x308 int mBackIndex
0x30c int mMarker
0x310 bool mHasControl
0x314 _func___cdecl_int_AnimProcessor_ptr_uint_FXLib_ptr_int_G2AnimCallbackMsg_int_int_void_ptr * mOldCallback
0x318 void * mOldCallbackData
0x31c VirtualMachine * mVirtualMachine
0x320 Object * mCurrentHostObject
0x324 schar mCurrInterpFramesOverride
```

### AnimReference

struct, size 0x4

```
0x0 ushort m_referenceType
0x2 AnimReferenceUnion m_index
```

### AnimSyncData

struct, size 0x10

```
0x0 float elapsed
0x4 float duration
0x8 float percent
0xc uchar:1 syncDoneFlag
0xc uchar:1 syncLoopingFlag
```

### AnimTransitionData

struct, size 0x14

```
0x0 bool snapshotFrom
0x1 bool snapshotTo
0x4 float startTime
0x8 float interpTime
0xc uchar * curve
0x10 AnimRootMotionInterpMode rootMotionMode
```

### CamTransitionParams

struct, size 0x34

```
0x0 CamTransitionParamType transitionParamType
0x4 float fTransitionTime
0x8 float fTransitionAngVel
0xc float fTransitionDistVel
0x10 CameraEaseType easeType
0x14 CamParamSyncType panSyncType
0x18 CamParamSyncType tiltSyncType
0x1c bool:1 matchEffects
0x20 float fCutThreshold_PanRad
0x24 float fCutThreshold_TiltRad
0x28 float fCutThreshold_DistanceSq
0x2c float fCustomPanRad
0x30 float fCustomTiltRad
```

### Camera

struct, size 0x348

```
0x0 bool m_bStartActive
0x1 bool m_bIgnorePlayerOverrides
0x2 bool m_bDelayCreateTilActivated
0x4 float m_dilationPercent
0x8 int m_screenID
0xc int m_inputControllerID
0x10 int m_inputControllerSource
0x14 bool m_bInputStartsEnabled
0x18 int m_cameraType
0x1c uint m_categoryHash
0x20 CameraControllerData m_cameraData
```

### CameraComponent

struct, size 0xCD0

```
0x10 Camera m_renderCamera
0x1a0 Camera m_camera
0x330 Camera m_oldCamera
0x4c0 Camera m_overrideRenderCamera
0x650 Camera m_overrideCamera
0x7e0 Camera m_oldOverrideCamera
0x970 float m_overrideBlendValue
0x974 int m_numCameraSets
0x978 CameraShake * m_pCameraShake
0x97c uint m_scCameraShakeID
0x980 int m_scCameraShakeIndex
0x984 float m_componentBlendWeight
0x988 bool m_isActive
0x990 ulong64 m_instanceID
0x9a0 ViewPlanes m_viewPlanes
0x9f0 int m_screenID
0x9f4 CameraComponent * m_dtpComponent
0x9f8 CameraComponent * m_dtpDefault
0x9fc bool m_ownInputController
0xa00 UniversalController * m_inputController
0xa10 CameraStackElement m_baseCameraElement
0xbd0 CameraStack m_defaultCameraStack
0xbe0 CameraStack m_stateControlStack
0xbf0 CameraStack m_combatStack
0xc00 CameraStack m_overrideStack
0xc10 CameraStack m_cineStack
0xc20 int m_stateControlStack_specialOverridenCameraID
0xc24 bool m_overrideStateControl
0xc28 int m_SCDebounceCounter
0xc2c SCCameraSuggestion m_SavedSCSuggestion
0xc78 float m_activationDelay
0xc7c bool m_activationDelayed
0xc80 SCDelayedActivation m_delayedObject
0xc90 bool m_handleTeleport
0xc91 bool m_isOverrideActive
0xc92 bool m_isCineOverrideActive
0xc93 bool m_isCineOrBoneCamOverrideActive
0xc94 bool m_componentBlockInputPitch
0xc95 bool m_componentBlockInputYaw
0xc96 bool m_componentBlockInputPan
0xc97 bool m_componentBlockInputTilt
0xc98 bool m_bHasDelayedResetCineController
0xc9c CamTransitionParams m_DelayedResetCineControllerTransitionParams
```

### CameraManager

struct, size 0x85220

```
0x0 UniversalController *[4] m_CameraInputControllers
0x10 ComponentSparseArray<CameraComponent,150> m_cameraComponentArray
0x851f0 ArrayMap<unsigned___int64,dtp::CameraComponent_*> m_unbornCameraComponentMap
0x851fc HashMap<unsigned_int,ActiveCameraQueue> m_activeComponentMap
0x85210 bool m_inModelView
0x85211 bool m_bResettingIntrosFlag
0x85212 bool m_CutDetectedDuringLastProcess
0x85214 UniversalController * m_CameraInputControllerPreCreate
```

### CameraShake

struct, size 0xC60

```
0x0 CameraComponent * m_pCameraComponent
0x10 CameraShakeData[16] m_cameraShakeData
0xc10 float[16] m_timeRemainders
0xc50 float m_overScale
```

### Controller

struct, size 0x10

```
0x0 uint script
0x4 char * actionScriptPath
0x8 char * callbackPrefix
0xc bool waitForAPI
```

### ControllerActionTracking

struct, size 0x40

```
0x0 Vector3 direction
0x10 Vector3 previousDirection
0x20 float analogValue
0x24 float previousAnalogValue
0x28 uint timeAnalogChanged
0x2c uint timeStateChanged
0x30 uint timePreviousState
0x34 uchar:1 directionIsLocalSpace
0x34 uchar:1 enabled
0x34 uchar:1 currentState
0x34 uchar:5 actionSource
```

### ExplorationCameraInput

struct, size 0x110

```
0x0 InputAdjustmentValues * dtpInitAdjust
0x4 InputEnableValues * dtpInitEnable
0x8 InvertInputValues * dtpInitInvert
0xc UniversalController * * m_inputController
0x10 float m_enableInputRot
0x14 float m_enableInputTilt
0x18 float m_enableInputPan
0x1c float m_enableInputTilt2
0x20 float m_enableInputZoom
0x24 float m_enableInputDolly
0x28 float m_enableInputTruckHoriz
0x2c float m_enableInputTruckVert
0x30 float m_inputInvertYaw
0x34 float m_inputInvertPitch
0x38 float m_inputInvertPan
0x3c float m_inputInvertTilt
0x40 float m_inputInvertHorizTruck
0x44 float m_inputInvertVertTruck
0x48 bool m_pcUiMouseLook
0x4c INPUTACTION m_actionDollyForward
0x50 INPUTACTION m_actionDollyBack
0x54 INPUTACTION m_actionDollyStick
0x58 INPUTACTION m_actionHorizTruck
0x5c INPUTACTION m_actionVertTruck
0x60 INPUTACTION m_actionPitch
0x64 INPUTACTION m_actionYaw
0x68 INPUTACTION m_actionZoomIn
0x6c INPUTACTION m_actionZoomOut
0x70 InputMultipliers m_coeff
0xb0 float m_blendingDampening
0xb4 uchar[16] m_blendWeightDampeningCurve
0xc4 uchar[16] m_nearYawLimitDampeningCurve
0xd4 DampingFilter m_yawDampeningFilter
0xe8 DampingFilter m_pitchDampeningFilter
0x100 ulong64 m_instanceID
```

### FreeCameraController

struct, size 0x1F0

```
0x160 float m_rotation
0x164 float m_tilt
0x168 float m_roll
0x170 Vector3 m_position
0x180 Quat m_orientation
0x190 Smoother<float> m_fov
0x1a8 bool m_inputEnabled
0x1ac int m_mode
0x1b0 bool m_deviceID
0x1b8 ulong64 m_instanceID
0x1c0 FreeCamController * dtpInit
0x1c4 float thetaModifier
0x1c8 float phiModifier
0x1cc float phiMax
0x1d0 float rollModifier
0x1d4 float thetaDeadZone
0x1d8 float phiDeadZone
0x1dc float xyModifier
0x1e0 float zModifier
```

### GameRender

struct, size 0x8F00

```
0x10 Screen[9] m_screens
0x8ef0 ScreenID m_currentScreen
0x8ef4 float m_fFrameTime
0x8ef8 ReflectionRender * m_reflectionRender
0x8efc int m_eventCallbackID
```

### ICameraController

struct, size 0x160

```
0x10 Smoother<CameraDepthOfField> m_depthOfField
0x80 Smoother<CameraBlurVignette> m_blurVignette
0xb0 Smoother<CameraColorVignette> m_colorVignette
0x140 Camera * m_camera
0x144 UniversalController * m_inputController
0x148 float m_dilationPercent
0x14c bool m_bIgnorePlayerOverrides
0x150 NtCameraLink m_ntCameraLink
```

### Index

struct, size 0x4

```
0x0 ushort cellIdx
0x2 ushort portalIdx
```

### InputActionMapper

struct, size 0x20

```
0x0 ActionResult * m_pActionResults
0x4 ActionState * m_pActionStates
0x8 ActionPart * m_pActionParts
0xc InputActionConfig * m_pConfig
0x10 InputSystem * m_pInputSys
0x14 Array<cdc::InputActionMapper::InputActionVetoCB_const_*> m_InputActionVeto
```

### InputDevice

struct, size 0x8

```
0x4 IPCNextInputReceiver * m_pReadNextInputCallback
```

### InputRemapDevice

struct, size 0xA8

```
0x8 SmoothAxis[2] m_smoothAxes
0x78 uint m_numSmoothAxis
0x7c float m_fSmoothingMultiplier
0x80 uint m_numButtons
0x84 uint m_numAxis
0x88 InputInfo * m_pButtonInfo
0x8c InputInfo * m_pRemappedButtonInfo
0x90 InputInfo * m_pAxisInfo
0x94 InputDevice * m_pBaseDevice
0x98 MappedButton * m_pButtonMap
0x9c uint * m_pAxisMap
0xa0 bool * m_pAxisInverted
0xa4 bool m_holdToWalk
0xa5 bool m_walking
0xa6 bool m_dontInterpolateAngle
```

### Matrix

struct, size 0x40

```
0x0 Vector4 col0
0x10 Vector4 col1
0x20 Vector4 col2
0x30 Vector4 col3
```

### MenuManager

struct, size 0x870

```
0x4 bool m_bIsScriptInputEnabled
0x8 MenuManagerListener * mEnterCombatMode
0xc MenuManagerListener * mExitCombatMode
0x10 MenuManagerListener * mCollectiblePickedUp
0x14 bool m_bQuitPromptActive
0x18 ScoreHUDData * m_pScoreHUDData
0x1c PointTracker * m_pPointTrackerData
0x20 HashMap<cdc::HashString,short> m_localStringMap
0x34 HashMap<cdc::HashString,MenuManager::PrecachedMovieInfoSet_*> m_PrecachedMovies
0x48 Callback2P<MenuManager,void,dtp::SessionEvent,void_*> * mNetSessionCallback
0x4c CursorMode m_PreviousCursorMode
0x50 Array<MenuManager::MenuCollectionEntry> m_collections
0x5c Array<MenuManager::MenuCollectionLoadRequest> m_pendingLoadRequests
0x68 char[128] m_overrideLoadScreen
0xe8 bool m_isChildMovieLoaded
0xe9 bool m_isSpecificDetailsSet
0xec float m_nextHintTimer
0xf0 uint m_PreviousFrameTime
0xf4 float m_campsiteUnloadCollectionTimer
0xf8 HashMap<dtp::GameTeam,ScoreLimitResultInfo> m_scoreLimitResultInfoMap
0x10c ScoreLimitGeneralInfo m_scoreLimitResultGeneralInfo
0x110 ImageLoaderManager * m_pImageLoaderManager
0x118 PlayerMenuData[1] m_playerData
0x7b0 bool m_allPlayerMenusBlocked
0x7b8 InstanceHandle m_objectiveBeaconHandle
0x7c0 WorldWaypointData m_waypointData
0x800 Array<CloseRequest> m_pendingCloseRequests
0x80c UIMenuScope m_scope
0x810 UIMenuScope m_pendingScope
0x814 ImageResource * newImageResource
0x818 bool inFastTravel
0x81c uint fastTravelTargetIntroID
0x820 bool m_onMouseClickCampsiteTutorial
0x824 CallbackBase2P<void,int,int> * m_pNotificationCallback
0x828 ArrayMap<int,EventListener_*> multiplayerIndicatorListeners
0x834 IScaleformMovieInstance * m_pSaveIcon
0x838 float m_SaveIconCloseTimer
0x83c IScaleformMovieInstance * m_pSubtitle
0x840 IScaleformMovieInstance * m_pSkipMovie
0x844 IScaleformMovieInstance * m_pHUDAdjustment
0x848 NetObjectHandle m_lastPlayerHandleCastingTheStorm
0x850 HashMap<unsigned___int64,MenuManager::HighlightParam> m_InstanceHighlightRefCount
0x864 Callback2P<MenuManager,void,int,int> m_ConfirmQuitGameCB
```

### Message

struct, size 0x638

```
0x0 int m_UserId
0x4 MessageType m_Type
0x8 int m_ID
0xc uint m_Flags
0x10 int m_Result
0x14 CallbackBase2P<void,int,int> * m_pCallback
0x18 CallbackBase0P<void> * m_pClearedCallback
0x1c bool m_bMarkForDelete
0x1d bool m_wideString
0x1e char[512] m_Message
0x21e wchar_t[512] m_WideMessage
0x620 int m_TitleID
0x624 int m_Button0ID
0x628 int m_Button1ID
0x62c int m_inputActionType
0x630 int m_inputActionEnabledFlag
0x634 int m_nTimeOutDuration
```

### PCRawKeyBoard

struct, size 0x40C

```
0x8 bool[257] m_curKeyDown
0x109 bool[257] m_prevKeyDown
0x20a bool[257] m_curScanKeyDown
0x30b bool[257] m_prevScanKeyDown
```

### PCRawMouse

struct, size 0xA0

```
0x8 bool m_receivedInput
0xc int m_mouseDX
0x10 int m_mouseX
0x14 int m_mouseDY
0x18 int m_mouseY
0x1c float m_mouseSens
0x20 bool m_enableSmoothing
0x24 MouseLinearSmoothHelper m_mouseSmoother
0x3c int m_mouseDWheel
0x40 Timer m_timer
0x58 uint m_prevTimeStamp
0x5c int m_updateID
0x60 bool[32] m_curButtonDown
0x80 bool[32] m_prevButtonDown
```

### PlayerStateControl

struct, size 0x18

```
0x4 SCAgent *[4] m_pSCAgent
0x14 StateControlUserData * m_pUserData
```

### SCAgent

struct, size 0xB1C0

```
0x0 int m_agentID
0x4 uchar m_agentIndex
0x8 SCAgentData * m_scAgentData
0xc Instance * m_instance
0x10 SCUserDataType m_scUserDataType
0x14 void * m_scUserData
0x20 SCAgentOperationalData m_scOperationalData
0x700 SCAgentHostedAnimData m_scHostedAnimData
0x710 bool m_agentActive
0x711 bool m_inTransition
0x714 uint m_numEventsHandled
0x718 int m_frameActive
0x71c float m_timeActive
0x720 float m_timeInState
0x724 int m_checkIncrement
0x728 StateControlEventListener[70] m_stateControlEventListeners
0x1678 SCStateData * m_currentState
0x167c SCTransitionData * m_currentTransition
0x1680 SCTransitionData * m_lastTransition
0x1684 _func___cdecl_void_SCAgent_ptr * m_postProcessActivityFunction
0x1688 SCEnumData m_enumData
0xb1a0 SCAgent * m_parentSCAgent
0xb1a4 SCAgent * m_childSCAgent
0xb1a8 int m_agentProcessingLayer
0xb1ac Array<SCAgent::EventTimeRecord> maEventTimes
0xb1b8 bool m_inCriticalSection
```

### SCAgentData

struct, size 0x54

```
0x0 ushort miDefaultStateRef
0x2 ushort miAnimProcessorID
0x4 void * mpParentAgent
0x8 EventEnum miTransitionToAnimGraph
0xc EventEnum miTransitionFromAnimGraph
0x10 ushort miNumStates
0x12 ushort miNumTransitions
0x14 ushort miNumEventHandlers
0x18 SCStateData * * mpSCStateRefList
0x1c SCTransitionData * * mpSCTransitionRefList
0x20 SCEventHandlerData * * mpSCEventHandlerRefList
0x24 SCStateData * mpSCStateList
0x28 SCTransitionData * mpSCTransitionList
0x2c SCEventHandlerData * mpSCEventHandlerList
0x30 uint:1 DebugAgentFlag
0x30 uint:1 DebugActivationFlag
0x30 uint:1 DebugStateFlag
0x30 uint:1 DebugStateChangeFlag
0x30 uint:1 DebugStatePropertiesFlag
0x30 uint:1 DebugStateActivitiesFlag
0x30 uint:1 DebugConditionCheckFlag
0x30 uint:1 DebugConditionPassFlag
0x31 uint:1 DebugConditionFailFlag
0x31 uint:1 DebugConditionDetailFlag
0x31 uint:1 DebugTransitionDetailFlag
0x31 uint:1 DebugPropertyDetailFlag
0x31 uint:1 DebugActivityDetailFlag
0x31 uint:1 DebugEventHandlerPassFlag
0x31 uint:1 DebugEventHandlerFailFlag
0x31 uint:1 DebugAgentOnScreenFlag
0x32 uint:1 DebugScriptSendEvent
0x32 int:15 __bitfieldpadding14
0x34 uint DebugEvents
0x38 uint:15 DebugPad
0x39 int:17 __bitfieldpadding32
0x3c int mDebugActivityConfirmation
0x40 int mDebugPropertyConfirmation
0x44 int mDebugConditionConfirmation
0x48 char * mpDebugDataFileName
0x4c char * mpDebugDataPath
0x50 EventEnum miEventString
```

### SCAgentOperationalData

struct, size 0x6E0

```
0x0 uint miAnimId
0x4 int miAnimEndTime
0x8 uint miLastSteeringCheckTime
0xc float mfLastSteeringDirection
0x10 float mfLastSteeringDiff
0x14 float mfLastSteeringDiffExtreme
0x18 float mfLastSteeringDiffOtherExtreme
0x1c uint miLastSteeringDirChangeTime
0x20 uint miLastSteeringChangeWiggleCount
0x24 float mfLastSteeringWobble
0x28 float mfLastSteeringWobbleRate
0x2c int miLastSteeringWobbleTime
0x30 Vector3 mvMorphVelocityDirection
0x40 Vector3 mvOldStepPosition
0x50 Vector3 mvNewStepPosition
0x60 float mfAnimPlaySpeed
0x64 int miAnimFrameCount
0x68 int miAnimResetOrientationFrame
0x6c uint miLastCriticalSection
0x70 uint miLastSteeringZone
0x74 uint miLastSteeringZoneGameTime
0x78 uint miLastSpeedZone
0x7c uint miLastSpeedZoneGameTime
0x80 Vector3 mvOriginalFacingDir
0x90 float mfAccumulatedTurnSinceStart
0x94 float mfSteeringCompensationTime
0x98 float mfSteeringCompensationLastAngle
0xa0 Vector3 mvLastSteeringDir
0xb0 uint miLastSteeringDirGameTime
0xb4 float miSpeedAnalogChangeRate
0xb8 float mfLastRunStateTimeActive
0xbc float mfLeanAngle
0xc0 float mfZAngVelThisFrame
0xc4 float mfXAngVelThisFrame
0xc8 float mfTwistAngle
0xcc uint miLastGroundTime
0xd0 uint miLastWallSlideTime
0xd4 uint miLastLowCeilingTime
0xd8 uint miLastLandingTime
0xdc uint miLastRopeTime
0xe0 uint miLastZiplineTime
0xe4 float mfTotalCompressionDuration
0xe8 float mfLastTurnAngle
0xec bool mLastTurnAngleSetThisFrame
0xf0 Matrix mmMarkupMatrix
0x130 uint miLookaheadInfo
0x140 Vector3 mvLookaheadDir
0x150 float mfLookaheadDistance
0x154 float mfLookbehindDistance
0x158 float mfAimYaw_UponTurnActivityEntry
0x15c float mfFacingYaw_UponTurnActivityEntry
0x160 float mfYawAccumulatedOffsetFromFirstAim_UponTurnActivityEntry
0x164 float mfClearanceHeight
0x170 AnimTargetInterp mAnimInterp
0x380 AttachData mAttachData
0x3b0 EnumMultipuleOutcomeResult mMultipleOutcomePrevious
0x3b4 AttachStateEnum mAttachStatePrevious
0x3b8 HpoleHelper mHpoleData
0x3c0 BBeamHelper mBBeamData
0x43c LedgeOperationalData mLedgeData
0x458 int miSlopeSlideLastTime
0x45c int miSlopeSlideFirstTime
0x460 int miTimeSinceProxySupport
0x464 uint miTimeOfJumpTakeoff
0x468 float mfHeightAtJumpTakeoff
0x46c uint miTimeInAirLostDueToTimeDilation
0x470 float mfDestAngle
0x474 bool mDoGravityProbeOnly
0x478 float mfZiplineSpeed
0x47c uint miPushContactTime
0x480 uint miPushAlarmReceivedTime
0x484 bool miGroundInFrontThisFrame
0x488 int miSpatialProbeLastRequestedProbeIndex
0x48c int miSpatialProbeProbeIndex_Stored
0x490 int miSpatialProbeSeizeRequestedProbeIndex
0x494 int miLastThreatGenerateTime
0x498 bool mbIsDyingState
0x499 bool mbDisableCodeScreenwipe
0x49c float mfSecondsToScreenwipe
0x4a0 float mfSecondsUntilReload
0x4a4 uint miDeathStartGameTime
0x4a8 bool mbLineProbeHitLastTime
0x4a9 bool mbHasAppliedFallDamage
0x4b0 MantleData mMantleData
0x4e0 uint miLastMantleTime
0x4e4 uint miLastMantleCancelTime
0x4f0 RetargetData mRetargetData
0x530 SprintTimer mSprintTimer
0x544 PlayerSC_GymnasticsChain mCurChain
0x560 AnimReference mScriptAnimRef
0x570 Vector3 mvSwimBoostVector
0x580 float mfSwimTurn180VelocityMagnitude
0x584 bool mbSwimLastMirroredStateRequestedInsteadOfMirroredMode
0x585 bool mbLastMirroredStateRequested
0x586 bool mbSwimCombatExtremeAngleTrans
0x588 float mfSwimLastHeadingLocalXYCur
0x58c float mfSwimClimboutTimer
0x590 bool mbSwimClimboutIsFrameAfterTimerElapsed
0x591 bool mbAsymmetricAnimUsedLastFrame
0x594 float mfDodgeTimer
0x598 float mfBlendVal1LastFrame
0x59c float mfBlendVal2LastFrame
0x5a0 bool mbLimbLockRestoredDefaults
0x5a1 bool mbLimbLockDisabled
0x5a2 bool mbLimbLockEnabled
0x5a3 bool mbTargetDamaged
0x5a4 bool mbMeleeCollisionEnabled
0x5a5 bool mbMeleeNextInputInWindow
0x5a6 bool mbMeleeTargetStartedDenyLunge_AfterMyMeleeMove
0x5a7 bool mbEventSenderInFrameInStateAlreadySent
0x5a8 bool miEquipMeleeWeaponForThisState_ActivityInProgress
0x5a9 bool m_bChangedMeleeMoveGroupSelectionIndex
0x5ac MeleeMove * m_pMeleeMoveGroup
0x5b0 float miTimeOfMeleeEntry
0x5b4 float mfTimeOfLastStrikeVolume
0x5b8 float mfFadeDelayFrames
0x5bc int miProxyContactRankDelayedRequest
0x5c0 int miProxyContactRankOld
0x5c4 JumpAirSteerTuneData mJumpAirSteerParms
0x604 bool mbJumpAirSteerStickHasBeenPressed
0x610 Vector3 mvTurnTowardTargetPosition
0x620 EnumCombatAnimSet meCombatAnimSet
0x624 uint miDrawGroupOnFlags
0x628 uint miDrawGroupOffFlags
0x62c uint miLastWallJumpTime
0x630 uint m_numWallJumps
0x634 uint miCachedWallCrawlDetectionFlags
0x638 uint miWallCrawlDetectionFlags
0x63c bool mbWallCrawlBlocked
0x640 GlobalEnum miAnimGraphTrigger
0x644 bool mbAnimGraphOldSystem
0x645 bool m_bNonInteractiveSetUp
0x648 int miUIChosenItemObjectIDBeforeSet
0x650 ulong64 mAnimTargetPartnerID
0x658 bool mAnimTargetDoSyncCheck
0x659 bool bAnimKickedOff
0x660 CombatAgentData mCombatData
0x690 MeleeMove * m_pSyncMeleeMovedVictim
0x694 GlobalEnum m_currentEvent
0x698 Msg * m_currentMsg
0x69c MarkUpBox * m_pLastAttachedMarkupBeforeInAir
0x6a0 bool m_autoCameraSwitch_switchLeft
0x6a1 bool m_autoCameraSwitch_switchRight
0x6a4 float m_lastRollTime
0x6a8 bool m_bCanAttachToRopeFromGround
0x6a9 bool m_bCanAttachToWallCrawlFromRope
0x6aa bool m_bCanAttachToLedgeFromRope
0x6ab bool m_bSnapTargetRequestedThisState
0x6ac Instance * m_bDeathFromAboveInstance
0x6b0 OrientMode m_savedMoverOrientMode
0x6b4 float m_fMeleeChargeTime
0x6b8 float m_currentAimPitch
0x6bc DScalar m_blockedAimPitchMaxLimit
0x6d0 InventoryStateEnum m_savedInventoryState
```

### SCStateData

struct, size 0x2C

```
0x0 short miUniqueID
0x2 AnimReference miAnimReference
0x6 ushort miParentStateRef
0x8 ushort mbIgnoreChildSettings
0xa ushort miNumProperties
0xc ushort miNumActivities
0xe ushort miNumTransitions
0x10 ushort miNumEventHandlers
0x12 ushort miNumEventSenders
0x14 SCPropertyData * msPropertyList
0x18 short * miActivityList
0x1c ushort * miTransitionList
0x20 ushort * miEventHandlerList
0x24 SCEventSenderData * miEventSenderList
0x28 char * mpDebugName
```

### SCTransitionData

struct, size 0x18

```
0x0 ushort mpDesiredState
0x2 ushort miNumModifiers
0x4 ushort miNumConditions
0x6 ushort miModifierMask
0x8 short * miModifierList
0xc SCConditionData * msConditionList
0x10 char * mpDebugName
0x14 bool mbDebugShowPassFail
```

### SetAction

struct, size 0x78

```
0x1c SetAction * m_dtpNodeData
0x20 ActionGraphInstanceHandle m_PlayerInstanceID
0x30 ActionGraphInstanceHandle m_instanceID
0x40 bool m_buttonOn
0x44 float m_analogValue
0x48 AGVector3 m_worldDir
0x54 AGVector3 m_localDir
0x60 AGVector3 m_destination
0x6c UniversalController * m_controller
0x70 bool m_triggered
```

### Space

struct, size 0xCC

```
0x8 uint m_spaceID
0xc Vec3 m_pos
0x18 Quat m_rotSpaceToWorld
0x28 Quat m_rotWorldToSpace
0x38 uint m_userData
0x3c Matrix m_matSpaceToWorld
0x7c Matrix m_matWorldToSpace
0xbc Array<bfx::SpaceComponent_*> m_components
```

### State

struct, size 0x110

```
0x0 Color m_color
0x10 float m_intensity
0x14 float m_attenuationCurveV
0x18 float m_range
0x1c float m_nearPlane
0x20 float m_umbra
0x24 float m_penumbra
0x28 float m_spotRadius
0x2c TextureMap * m_pModulationMap
0x30 Matrix m_worldToModulation
0x70 Matrix m_lightToWorld
0xb0 Matrix m_worldToLight
0xf0 bool m_shadowFadeEnabled
0xf4 float m_shadowFadeStart
0xf8 float m_shadowFadeEnd
0xfc uint m_numShadowMaps
0x100 IRenderScene * m_pScene
```

### StateControlEventListener

struct, size 0x38

```
0x28 SCAgent * m_pSCAgent
0x2c ListenerStatus m_listenerStatus
0x30 SCEventHandlerData * m_pEventHandlerDTP
```

### Symbol

struct, size 0xC

```
0x0 GString SymbolName
0x4 int CharacterId
0x8 uint BindIndex
```

## First used in world-and-saves.md

### AGLoadUnitNode

struct, size 0x28

```
0x1c uint m_unitID
0x20 int m_startCheckpointID
0x24 bool m_cancelNextUnload
```

### Count

struct, size 0x4

```
0x0 int m_count
```

### DestructibleComponent

struct, size 0x38

```
0x0 Breakable mainBreakable
```

### FocusPoint

struct, size 0x30

```
0x0 Vector3 m_position
0x10 int m_streamUnitID
0x14 int m_lastStreamID
0x18 bool m_bUnitHasChanged
0x1c ISceneCell * m_pStreamingCell
0x20 bool m_bFocusCellsChanged
```

### GameShell

struct, size 0x698

```
0x4 char[1024] m_commandLine
0x404 char[128] m_listenAddress
0x484 char[128] m_hostUserName
0x504 char[128] m_startUnitName
0x584 char[128] m_worldName
0x604 char[128] m_levelNum
0x684 bool m_bStartingServerFromCmdLine
0x685 bool m_bStartingClientFromCmdLine
0x686 bool m_hasWorldName
0x687 bool m_hasLevelNum
0x688 bool m_finishedLoading
0x689 bool m_garbageCollectNextFrame
0x68c List<cdc::UpdateLoopCallback_*> m_updateCallbackList
0x690 bool m_useArgfile
0x691 bool m_useExternalCinematics
0x692 bool m_createDongleFile
0x693 bool m_createDumps
0x694 bool m_externalConnection
0x695 bool m_quitGame
0x696 bool m_pauseFlag
```

### GameTeam

enum

```
GameTeam_None=0
GameTeam_TeamA=1
GameTeam_TeamB=2
GameTeam_Human=3
GameTeam_Survivor=4
GameTeam_Invader=5
GameTeam_Scavenger=6
GameTeam_Oni=7
GameTeam_Animal=8
GameTeam_Animal_Bird=9
GameTeam_Animal_Small=10
GameTeam_Animal_Large=11
GameTeam_Animal_Aggressive=12
GameTeam_Max=13
```

### GameTracker

struct, size 0x190

```
0x108 bool bWaitingOnCineToCompleteLevelLoad
0x109 char[128] baseAreaName
```

### InstanceFlags

struct, size 0x2

```
0x0 ushort:1 m_flagRemove
0x0 ushort:1 m_flagSelected
0x0 ushort:1 m_flagInsertedLive
0x0 ushort:1 m_flagDontFreezeInFreezeTime
0x0 ushort:1 m_flagCinematicActor
0x0 ushort:1 m_individualRadialIntro
0x0 ushort:1 m_flagDeactivated
0x0 ushort:1 m_flagTransformsUpdated
0x1 ushort:1 m_flagIsUberObjectComposite
0x1 ushort:1 m_flagIsUberObjectSection
0x1 ushort:1 m_flagIsPlayer
0x1 ushort:1 m_flagIsNPC
0x1 ushort:1 m_flagIsShard
0x1 ushort:1 m_flagDelayRemove
0x1 ushort:1 m_flagIsCorpse
0x1 ushort:1 m_flagRemovingOverTime
```

### InteractComponent

struct, size 0x4B0

```
0x10 Instance * m_instance
0x14 InteractComponent * m_dtp
0x18 ulong64 m_interacterInstanceID
0x20 Vector3 m_interpStartPosition
0x30 Vector3 m_interpStopPosition
0x40 Quat m_interpStartRotation
0x50 Quat m_interpStopRotation
0x60 float m_interpCurrentFrames
0x64 float m_interpTotalFrames
0x68 bool m_bInterpAllowed
0x69 bool m_bInterpActive
0x6a bool m_disabled
0x6c uint m_numInteracts
0x70 uint m_propDisabledFlags
0x74 uint[8] m_nextUsageTime
0x98 InteractiveObjectUserInfo[8][8] m_userInfo
0x498 Array<InteractDatabase::ProfileInfo_*> m_profInfos
```

### InteractProfile

struct, size 0xA0

```
0x0 char * name
0x4 uint nameHash
0x8 Volume * volume
0xc uint inputAction
0x10 int promptType
0x14 bool:1 enabled
0x14 schar:7 __bitfieldpadding5
0x18 int disableOnEnd
0x1c bool:1 fairnessArbitration
0x1c schar:7 __bitfieldpadding7
0x20 int fairnessArbitrationTime
0x24 bool:1 exclusive
0x24 bool:1 invulnerable
0x24 bool:1 skipRequestState
0x24 schar:5 __bitfieldpadding9
0x25 uchar numSimultaneousPlayers
0x26 bool:1 debug
0x26 bool:1 useCompositeObjectScript
0x26 schar:6 __bitfieldpadding13
0x28 int endCondition
0x2c EndConditionUnion endConditionData
0x30 int alignment
0x34 AlignmentUnion alignmentData
0x58 PostInteractAction postInteractAction
0x5c AnimGraphGoalInteractType goal
0x64 bool:1 skipModeCheck
0x64 bool:1 closeAndBlockWeaponSelect
0x64 schar:6 __bitfieldpadding21
0x68 int * modeList
0x6c uint modeListSize
0x70 ushort * traitList
0x74 uint traitListSize
0x78 ushort * blockTraitList
0x7c uint blockTraitListSize
0x80 uint m_numInventoryRequirements
0x84 int * m_inventoryRequirements
0x88 bool m_bApplyInventoryRequirementsOnBegin
0x89 bool m_bApplyInventoryRequirementsOnEnd
0x8a bool m_bDontGiveItem
0x8c uint weaponLoadout
0x90 int m_proxyOption
0x94 int m_priority
0x98 float m_speedLimit
0x9c bool m_allowHitReact
0x9d bool m_bNotWhileLightingTorch
```

### JobChain

struct, size 0x8

```
0x0 JobChainImpl * m_impl
0x4 bool m_started
```

### Level

struct, size 0x60

```
0x0 Terrain * terrain
0x4 float waterZLevel
0x8 char * worldName
0xc short * SignalIDList
0x10 uint versionNumber
0x14 uint guiID
0x18 int streamUnitID
0x1c short * * WeatherHeightmapData
0x20 void * pCdcPlannerData
0x24 void * pVolumetricPlannerData
0x28 void * pSoundSpatialData
0x2c UnitData * pUnitData
0x30 ADMD * pADMDData
0x40 Vector3 sceneCenterOffset
0x50 void * pSceneData
```

### LootComponent

struct, size 0x44

```
0x0 uint m_lootItemCount
0x4 LootItem * m_lootList
0x8 uint m_regionLootItemCount
0xc RegionLootItem * m_regionLootList
0x10 bool m_removeInvalidAmmo
0x11 bool m_removeFullAmmo
0x12 bool m_loseOpportunityOnDestruct
0x14 ContingencyLootItem m_contingencyLoot
0x28 uint m_drawgroupHideListCount
0x2c int * m_drawgroupHideList
0x30 uint m_drawgroupUnhideListCount
0x34 int * m_drawgroupUnhideList
0x38 bool m_deactivateSurvivalInstinct
0x39 bool m_incrementCorpseLootedSEMStat
0x3c uint m_lootMultiplierCount
0x40 LootMultiplier * m_lootMultiplierList
```

### MSThreadedFileSystem

struct, size 0x13DE8

```
0x13bc0 void * m_hThread
0x13bc4 void * m_hThreadEvent
0x13bc8 _RTL_CRITICAL_SECTION m_criticalSection
0x13be0 MSFileEventManager m_eventManager
```

### MainState

enum

```
MS_NONE=0
MS_PLAYGAME=1
MS_LOADLEVEL=2
MS_DISPLAY_MAIN_MENU=3
MS_LOADLEVEL_WAITONINPUT=4
MS_CREATE_NET_GAME=5
MS_JOIN_NET_GAME=6
MS_LEAVE_NET_GAME=7
MS_END_NET_ROUND=8
MS_WAIT_FOR_GAME=9
MS_NUM_STATES=10
```

### MathUtil

struct, size 0x4

```
0x0 int _junk_to_prevent_compiler_warning_
```

### ModObjState

struct, size 0xB4

```
0x0 objstate * initialState
0x4 objstate * currentState
0x8 objstate * targetState
0xc Instance * m_pUserInstance
0x10 uint listenFlags
0x14 uint transitionFlags
0x18 float accumulatedEffect
0x1c float[32] accumulatedStimulus
0x9c float fFrameDamage
0xa0 float timeInState
0xa4 objreaction * lastReaction
0xa8 objreaction * mostRecentReaction
0xac uint muDamageTypes
0xb0 int parentIntroUniqueID
```

### Mode

enum

```
kMayShuffleRequests=0
kSuspended=1
kBypassArchive=2
```

### ModifiableComponent

struct, size 0x18

```
0x10 ModObjState * m_modObjData
```

### MultibodyClient

struct, size 0x2320

```
0x2100 int m_warningLife
0x2104 char[512] m_warning
0x2304 int m_timeStamp
0x2308 ushort m_partialStepState
0x230c float m_partialStep_dt
0x2310 _func___cdecl_bool_MeshInstance_ptr_void_ptr * explosionVsMeshCallbackFcn
0x2314 _func___cdecl_bool_CollisionPrimitive_ptr_void_ptr * explosionVsGeomCallbackFcn
```

### NetManagerBase

struct, size 0x40

```
0x8 NetSessionManagerBase * m_pSessionManager
0xc NetErrorManagerBase * m_pErrorManager
0x10 NetComLayer * m_pComLayer
0x14 NetDebugger * m_pNetDebugger
0x18 List<cdc::NetManagerBase::CreateComponentDM> m_createComponentDMs
0x1c List<NetObjectHandle> m_createDuplicas
0x20 ulong64 m_TimeDelta
0x28 ulong64 m_TimePrev
0x30 bool m_bDebugComponentDMs
0x34 char * m_assertFile
0x38 uint m_assertLine
```

### NetObjectHandle

struct, size 0x8

```
0x0 ulong64 Data
```

### NetSyncComponentManager

struct, size 0xC100

```
0x0 ComponentSparseArray<NetSyncComponent,20> m_componentArray
```

### PCDX11RenderDevice

struct, size 0x161710

```
0x17a0 PCDX11RenderTarget * m_pDebugRT
0x17b0 LineBatcher m_lineBatcher
0x20c00 float m_fLineBatcherStereoDepthFor2D
0x20c04 VertexDecl *[7] m_drawVertexDecls
0x20c20 PCDX11StreamDecl * m_lineVertexStreamDecl
0x20c24 PCDX11StreamDecl * m_vertex2DStreamDecl
0x20c28 PCDX11StreamDecl * m_position3DStreamDecl
0x20c2c PCDX11ShaderLib * m_pSimplePrimPS
0x20c30 PCDX11ShaderLib * m_pSimplePrimVS2D
0x20c34 PCDX11ShaderLib * m_pSimplePrimVS3D
0x20c38 PCDX11ShaderLib * m_pPassThroughVS
0x20c3c PCDX11ShaderLib * m_pCopySurfaceVS
0x20c40 PCDX11ShaderLib * m_pCopySurfacePS
0x20c44 PCDX11ShaderLib * m_pPosition3DVS
0x20c48 PCDX11ShaderLib * m_pPositionPassthroughVS
0x20c4c PCDX11ShaderLib * m_pMLAASeperatingLinesPS
0x20c50 PCDX11ShaderLib * m_pMLAALineLengthPS
0x20c54 PCDX11ShaderLib * m_pMLAABlendPS
0x20c58 PCDX11ShaderLib * m_pFXAAPS
0x20c5c PCDX11ShaderLib * m_pBinkSwizzlePS
0x20c60 PCDX11ShaderLib * m_pSimplePrimPSDepthWrite
0x20c64 PCDX11ShaderLib * m_pWriteInterleavedPS
0x20c68 PCDX11ShaderLib * m_pDitheredBlitPS
0x20c6c PCDX11ShaderLib * m_pBlurCS
0x20c70 PCDX11ShaderLib * m_pWeightedBlurCS
0x20c74 PCDX11ShaderLib * m_pDownsampleCS
0x20c78 PCDX11ShaderLib * m_pBokehPS
0x20c7c PCDX11ShaderLib * m_pBokehCS
0x20c80 PCDX11ShaderLib * m_pHDAOCS
0x20c84 PCDX11ShaderLib * m_pHDAODownsampleCS
0x20c88 PCDX11ShaderLib * m_pHairSimACS
0x20c8c PCDX11ShaderLib * m_pHairSimBCS
0x20c90 PCDX11ShaderLib * m_pHairSimCCS
0x20c94 PCDX11ShaderLib * m_pHairSimDCS
0x20c98 PCDX11ShaderLib * m_pHairSimECS
0x20c9c PCDX11ShaderLib * m_pHairABufferFillInstancingVS
0x20ca0 PCDX11ShaderLib * m_pHairABufferFillPS
0x20ca4 PCDX11ShaderLib * m_pHairKBufferSortAndDrawPS
0x20ca8 PCDX11ShaderLib * m_pHairDepthWritePS
0x20cac PCDX11ShaderLib * m_pHairFullScreenVS
0x20cb0 PCDX11ShaderLib * m_pHairShadowVS
0x20cb4 PCDX11ShaderLib * m_pPostprocessPixelShaderLib
0x20cb8 PCDX11ShaderLib * m_pSSGICS
0x20cbc PCDX11ShaderLib * m_pSSGIDownsampleCS
0x20cc0 PCDX11ShaderLib * m_pSSGIApplyPS
0x20cc4 PCDX11ShaderLib * m_pHBAOPS
0x20cc8 PCDX11ShaderLib * m_pWaveParticleVS
0x20ccc PCDX11ShaderLib * m_pWaveParticleGS
0x20cd0 PCDX11ShaderLib * m_pWaveParticlePS
0x20cd4 PCDX11ShaderLib * m_pWaveParticleNormalVS
0x20cd8 PCDX11ShaderLib * m_pWaveParticleNormalPS
0x20cdc PCDX11Material *[7][2] m_pSimplePrimMaterials
0x20d14 PCDX11Material * m_pBinkSwizzleMaterial
0x20d18 bool m_isFrameFailed
0x20d19 bool m_skipEndFrameCallback
0x20d1c PCDX11IrradianceState m_cachedIrradianceState
0x20d8c PCDX11IrradianceState * m_pCurrentIrradianceState
0x20d90 PCDX11RenderContext * m_pOverrideContext
0x20d94 PCDX11RenderContext * m_pDefaultContext
0x20d98 PCDX11RenderContext * m_pCreateContext
0x20d9c PCDX11RenderTarget * m_pRenderTarget
0x20da0 PCDX11DepthBuffer * m_pDepthBuffer
0x20da4 PCDX11SubFrame * m_pCurrentSubFrameCapture
0x20da8 PCDX11SubFrame * m_pCurrentSubFrameFlush
0x20dac PCDX11SubFrame * m_pSubFramesHead
0x20db0 PCDX11SubFrame * m_pSubFramesTail
0x20db4 PCDX11Pool * m_pDynamicVertexPool
0x20db8 PCDX11Pool * m_pDynamicIndexPool
0x20dbc PCDX11StaticPool * m_pStaticVertexPool
0x20dc0 PCDX11StaticPool * m_pStaticIndexPool
0x20dc4 PCDX11BufferPool * m_pConstantBufferPool
0x20dc8 PCDX11VertexShaderTable m_LegacyVST
0x20de4 PCDX11VertexShaderTable m_colorVST
0x20e00 PCDX11VertexShaderTable m_errorVST
0x20e1c PCDX11VertexShaderTable m_velocityVST
0x20e38 PCDX11PixelShaderTable m_zPassPST
0x20e54 PCDX11PixelShaderTable m_colorPST
0x20e70 PCDX11PixelShaderTable m_shadowMapPassPST
0x20e8c PCDX11PixelShaderTable m_fogPST
0x20ea8 PCDX11PixelShaderTable m_errorPST
0x20ec4 PCDX11PixelShaderTable m_velocityPST
0x20ee0 TransientHeapAllocator m_instanceDataFrameHeap
0x20f10 uchar[1310720] m_pInternalHeapMemory
0x160f10 ThreadSafeMemHeapAllocator m_internalHeap
0x1613ac PCDX11BufferManager * m_pBufferManager
0x1613b0 PCDX11StreamDeclManager m_streamDeclManager
0x1613cc PCDX11Texture * m_pDummyWhiteTexture
0x1613d0 PCDX11Texture * m_pDummyBlackTexture
0x1613d4 PCDX11Texture * m_pDummyNormalMap
0x1613d8 PCDX11Texture * m_pDummyCubeMap
0x1613dc PCDX11Texture * m_pDummyVolumeMap
0x1613e0 MaterialData * m_pErrorMaterialData
0x1613e4 ushort * m_pQuadsIndexData
0x1613e8 PCDX11SimpleStaticIndexBuffer * m_pQuadsIndexBuffer
0x1613ec PCDX11MatrixState * m_pSharedMatrixState
0x1613f0 PCDX11MatrixState * m_pSharedMatrixStateFlush
0x1613f4 PCDX11RenderFrameState[2] m_renderFrameState
0x16143c PCDX11RenderFrameState * m_pRenderFrameStateCurrent
0x161440 PCDX11RenderFrameState * m_pRenderFrameStateFlush
0x161444 uint m_desiredWidth
0x161448 uint m_desiredHeight
0x16144c char[260] m_gameRoot
0x161550 char[260] m_cdcRoot
0x161654 HWND__ * m_hwnd
0x161658 PCDX11SimpleStaticVertexBuffer * m_pFullScreenQuadVB
0x16165c PCDX11SimpleDynamicVertexBuffer * m_pQuadVB
0x161660 PCDX11TerrainState * m_pTerrainState
0x161664 IMFRenderList * m_pIMFRenderList
0x161668 bool m_delayedStereoRenderingLeftEye
0x16166c ID3D11DeviceContext * m_pImmediateContext
0x161670 PCDX11DeferredUpdate * m_pDeferredUpdatesWrite
0x161674 PCDX11DeferredUpdate * m_pDeferredUpdatesRead
0x161678 MulticoreMode m_multicoreModeSetting
0x16167c MulticoreMode m_multicoreMode
0x161680 uint m_activeRenderCount
0x161684 void * m_renderThreadIdle
0x161688 void * m_semFrameState
0x16168c void * m_evtFrameSwitch
0x161690 void * m_postCollectThread
0x161694 void * m_evtPostCollectFire
0x161698 void * m_flushThread
0x16169c void * m_semFlushFire
0x1616a0 _RTL_CRITICAL_SECTION m_csDeferredUpdate
0x1616b8 _RTL_CRITICAL_SECTION m_csActiveRenderCount
0x1616d0 CommandList m_postCollectCommandList
0x1616ec CommandList m_flushCommandList
0x161708 bool m_postCollectIsActive
0x16170c uint m_frameIndexFlushIncremental
```

### PauseGroupEnum

enum

```
PauseGroupEnum_PauseMenu=0
PauseGroupEnum_RadialSelect=1
PauseGroupEnum_StatusMenu=2
PauseGroupEnum_Tutorial=3
PauseGroupEnum_Guide=4
```

### PauseQueue

struct, size 0x14

```
0x0 List<cdc::PauseQueue::PauseItem> m_PauseRequests
0x4 List<cdc::PauseQueue::PauseItem> m_UnpauseRequests
0x8 List<cdc::PauseQueue::PauseItem> m_PauseBlocked
0xc List<cdc::PauseQueue::PauseItem> m_ConstantListeners
0x10 bool m_bPaused
```

### PlayerMenuData

struct, size 0x698

```
0x0 int introUniqueID
0x4 Player * player
0x8 GlobalEnum lastWeapon
0xc GlobalEnum currentWeapon
0x10 bool ammoChanged
0x11 bool inCinematic
0x12 bool inSIS
0x14 int outOfCinematicCountdown
0x18 HealthComponent * healthComponent
0x1c bool openRadialRequested
0x1d bool openGrappleRequested
0x1e bool openStatusMenuRequested
0x1f bool openStatusMenuFullScreenRequested
0x20 bool closeStatusMenuRequested
0x21 bool blocked
0x22 bool blockHUD
0x24 float blockedForScriptedTime
0x28 bool hidden
0x29 bool isInAimingMode
0x2c IScaleformMovieInstance * statusMenu
0x30 IScaleformMovieInstance * statusMenuFullScreen
0x34 int statusMenuPanelNo
0x38 bool statusMenuUp
0x39 bool StatusMenuFullScreeShown
0x3a bool statusMenuAutoOpenRequested
0x3c ImageResource * mapBackgroundTexture
0x40 float statusMenuJustCloseTimer
0x44 float pauseMenuJustCloseTimer
0x48 int statusMenuCloseFrameCount
0x4c StatusMenuJumpToCollectibleData statusMenuCollectibleJumpData
0x58 bool statusMenuInMapCollectibleView
0x5c IScaleformMovieInstance * grappleIndicator
0x60 GrappleIndicatorType grappleIndicatorType
0x64 ArrayMap<dtp::UIMenuType,ImageLoaderManager_*> menuImageLoaderMap
0x70 IScaleformMovieInstance * actionPrompt
0x74 ActionPromptData[16] actionPromptStack
0x1b4 int actionPromptCurrent
0x1b8 int actionPromptStackSize
0x1bc bool actionPromptShouldClose
0x1bd bool actionPromptPassOrFail
0x1c0 float actionPromptCloseTimer
0x1c4 IScaleformMovieInstance * campsiteSkill
0x1c8 IScaleformMovieInstance * campsiteProgress
0x1cc IScaleformMovieInstance * campsiteCrafting
0x1d0 Array<IScaleformMovieInstance_*> campsiteCraftingMarkerMovies
0x1dc ModelBoneOrMarkerReferenceWithContext[15] campsiteCraftingModelMarkers
0x218 IScaleformMovieInstance * campsiteTravel
0x21c IScaleformMovieInstance * campsiteNavigation
0x220 IScaleformMovieInstance * campsiteFullScreen
0x224 IScaleformMovieInstance * campsiteSkillFullScreen
0x228 IScaleformMovieInstance * campsiteTravelFullScreen
0x22c IScaleformMovieInstance * campsiteCraftingFullScreen
0x230 bool openCampsiteMicroRequested
0x231 bool isFastTravelCamp
0x232 bool openCampsiteFullScreenRequested
0x234 int closeCampsiteTimer
0x238 int campsitePanelID
0x23c bool CampsiteFullScreenOn
0x23d bool CampsiteInPanelCategory
0x240 int campsiteProgressIntroID
0x244 int campsiteSkillIntroID
0x248 int campsiteCraftingIntroID
0x24c int campsiteTravelIntroID
0x250 int campsiteIntroID
0x254 int campsiteAttachInstance1
0x258 int campsiteAttachInstance2
0x25c int campsiteAttachInstance3
0x260 bool isMiniCamp
0x261 bool isInCamp
0x264 ModelBoneOrMarkerReferenceWithContext * campsiteMarkerData
0x268 int performRepairDelay
0x26c int prePerformRepareDelay
0x270 int acceptClosingTutorialDelay
0x274 int skipCampsiteTutorialCameraTimer
0x278 bool InCampsiteTutorial
0x279 bool InCampsiteSalvageTutorial
0x27a bool InCampsiteSkillTutorial
0x27b bool InCampsiteTravelTutorial
0x27c bool InBrokenWeaponPopup
0x27d bool performedUpgrade
0x27e bool stopProcessingCampsiteScript
0x280 IScaleformMovieInstance * uiPlusActionPrompt
0x284 IScaleformMovieInstance * uiPlusMessagePrompt
0x288 float uiPlusMessagPromptCloseTimer
0x28c bool uiPlusMessageActive
0x28d bool campsiteStartFastTravelTimer
0x290 float campsiteFastTravelTimer
0x294 char * fastTravelLevelName
0x298 WeaponSelectorData weaponSelectorData
0x2e0 IScaleformMovieInstance * objectiveIndicator
0x2e4 uint numActiveIndicators
0x2e8 float objectiveIndicatorHalfHeight
0x2ec float objectiveIndicatorHalfWidth
0x2f0 float waypointIndicatorHalfHeight
0x2f4 float waypointIndicatorHalfWidth
0x2f8 IScaleformMovieInstance * tutorialMenu
0x300 ReticleData reticleData
0x3f8 AmmoCountData ammoCountData
0x588 IScaleformMovieInstance * reload
0x58c IScaleformMovieInstance * regionComplete
0x590 Array<EnemyDamageData> recentAttackersList
0x59c uint drawGroupFlagsForOwnedTraits_Bow
0x5a0 uint drawGroupFlagsForOwnedTraits_Shotgun
0x5a4 uint drawGroupFlagsForOwnedTraits_Machinegun
0x5a8 uint drawGroupFlagsForOwnedTraits_Pistol
0x5ac uint drawGroupFlagsForOwnedTraits_Axe
0x5b0 uint drawGroupFlagsHideForOwnedTraits_Bow
0x5b4 uint drawGroupFlagsHideForOwnedTraits_Shotgun
0x5b8 uint drawGroupFlagsHideForOwnedTraits_Machinegun
0x5bc uint drawGroupFlagsHideForOwnedTraits_Pistol
0x5c0 uint drawGroupFlagsHideForOwnedTraits_Axe
0x5c4 ArrayMap<int,MultiplayerIndicatorData> multiplayerIndicators
0x5d0 Array<int> multiplayerReviveIndicatorExclusions
0x5dc ArrayMap<signed_char,IScaleformMovieInstance_*> multiplayerPingToolLocations
0x5e8 IScaleformMovieInstance * multiplayerHUD
0x5ec bool openMultiplayerHUDRequested
0x5f0 IScaleformMovieInstance * multiplayerInGameWeaponLoadout
0x5f4 int currentWeaponLoadoutIndex
0x5f8 Queue<RewardData,cdc::List<RewardData>_> multiplayerRewardQueue
0x5fc EventListener * multiplayerChallengeCompleteListener
0x600 bool multiplayerChallengeActive
0x604 ArrayMap<unsigned_char,GFxValue> multiplayerAdaptationsDurationMCs
0x610 List<unsigned_char> multiplayerAdaptationPopupsQueue
0x618 GFxValue multiplayerHUDRoot
0x628 ArrayMap<MultiplayerCountdownType,MultiplayerCountdownData> multiplayerCountdowns
0x634 MultiplayerCountdownType multiplayerOpenedCountdown
0x638 InstinctMessageData multiplayerInstinctMessageData
0x648 EventListener * multiplayerSpecialWeaponListener
0x64c Queue<NetObjectHandle,cdc::List<NetObjectHandle>_> multiplayerSpecialWeaponQueue
0x650 UniversalController * uiInputController
0x654 EventListener *[3] multiplayerSandstormListeners
0x660 EventListener *[4] multiplayerSmokeListeners
0x670 EventListener *[3] multiplayerFlareListeners
0x67c EventListener *[1] multiplayerFlashListeners
0x680 HashMap<unsigned___int64,unsigned_int> gamertagVisibility
```

### PlayerNetworkLocation

enum

```
kLocalPlayer=0
kRemotePlayer=1
```

### PlayerSaveData

struct, size 0xF2C

```
0x0 uint valid
0x4 int currentPlayerObjectID
0x8 uint abilities
0xc uint playerEventHistory
0x10 uint playerEventHistory2
0x14 uint RADHistory
0x18 int mainInventoryObjectsCount
0x1c int currentUIChosenWeaponID
0x20 int[50] mainInventoryObjects
0xe8 int[50] mainInventoryObjectsResourceCount
0x1b0 uint m_savedAmmoCount
0x1b4 SavedAmmo[64] m_savedAmmo
0x3b4 InventoryStateEnum m_overridenInventoryState
0x3b8 uint m_xp
0x3bc uint m_xpBookmark
0x3c0 uint m_experienceLevel
0x3c4 uint m_skillPoints
0x3c8 float m_ap
0x3cc uint m_shots
0x3d0 uint m_hits
0x3d4 uint m_headshots
0x3d8 uint m_kills
0x3dc uint m_melleekills
0x3e0 uint m_bowShots
0x3e4 uint m_bowHits
0x3e8 uint m_bowHeadshots
0x3ec uint m_bowKills
0x3f0 uint m_shotgunShots
0x3f4 uint m_shotgunHits
0x3f8 uint m_shotgunHeadshots
0x3fc uint m_shotgunKills
0x400 uint m_machinegunShots
0x404 uint m_machinegunHits
0x408 uint m_machinegunHeadshots
0x40c uint m_machinegunKills
0x410 uint m_pistolShots
0x414 uint m_pistolHits
0x418 uint m_pistolHeadshots
0x41c uint m_pistolKills
0x420 uint m_travelDistance
0x424 int m_OutfitID
0x428 int m_OutfitState
0x42c SavedActionProgress[64] m_actionProgress
0x72c uint[512] m_achievementCounts
```

### PortableComponent

struct, size 0x1A0

```
0x10 float m_throwWindup
0x14 float m_hackDisableTimer
0x20 Vector3 m_par_pos
0x30 Vector3 m_par_vel
0x40 Vector3 m_par_acc
0x50 float m_linearDrag
0x54 float m_mass
0x58 int m_segmentHit
0x5c bool m_bDropRequested
0x60 uint mode
0x64 EngagementProp * m_pickupEngagementProp
0x68 EngagementProp * m_uninsertEngagementProp
0x6c Instance * m_instance
0x70 PortableComponent * m_DTP
0x78 InstanceHandle m_ownerHandle
0x80 InstanceHandle m_previousOwnerHandle
0x90 Vector3 m_ziplineOffsetToInstance
0xa0 Vector3 m_ziplineStartPoint
0xb0 Vector3 m_ziplineEndPoint
0xc0 Euler m_ziplineRotation
0xd0 float m_ziplineInverseLength
0xe0 Vector3 m_ziplineInstanceLastPosition
0xf0 uint m_ziplineInitialTimeMs
0xf4 float m_ziplineAlpha
0xf8 float m_ziplineBeta
0xfc uint m_flags
0x100 int m_attachMarkerID
0x104 HMarker m_dynamicMarker
0x124 EngagementProp * m_pActiveEngagementProp
0x128 uint m_thrownTime
0x12c uchar m_MP_Carry_PosUpdate_Counter
0x130 PlannerPhysobData m_plannerPhysobData
0x190 PortablePropData * m_portablePropData
0x194 EngagementProp * pEngagementProp
0x198 uint numEngagementProps
0x19c rigidbody * m_pRigidBodyProp
```

### Request

struct, size 0x102C

```
0x8 char[4096] m_pFileName
0x1008 RequestState m_state
0x100c FileRequest * m_pRequest
0x1010 FileReceiver * m_pReceiver
0x1014 Request * m_pNext
0x1018 FileSystemVerifier * m_pFS
0x101c int m_ref
0x1020 Priority m_priority
0x1024 uint m_verifyOffset
0x1028 char * m_pLockData
```

### RigidbodyComponent

struct, size 0x40

```
0x10 Vector3 m_centerOfMass
0x20 Instance * m_instance
0x24 Array<cdc::MultibodyEvent> m_events
0x30 PhysicsBody * m_body
0x34 PhysicalComponent * m_pRigidBodyDTP
0x38 RigidbodyComponentFlags m_flags
```

### SaveInfo

struct, size 0x1400B0

```
0x0 SaveProgressData m_saveProgressData
0x28 RetroSave m_retroSave
0x2148 uint m_infoSize
0x214c uchar[1294000] m_infoStart
0x13dffc uchar[8188] m_deadBits
0x13fff8 SavedBasic * m_firstDeleteBlock
0x13fffc uint m_magicNumber
0x140000 SaveDataSizeInfo m_sizeInfo
0x1400a8 uint m_liveInstanceBlockMarker
```

### SaveLoad

struct, size 0xE8

```
0x0 bool m_bProcessingRequest
0x1 bool m_bProcessingAction
0x2 bool m_saveBlocked
0x4 FilePacket m_filePacketData
0xd4 bool m_createNewSaveGame
0xd5 bool m_createNewSaveProfile
0xd6 bool m_saveGameLoadFailed
0xd8 List<SaveLoadAction> m_actionQueue
0xdc Callback2P<SaveLoad,void,int,int> m_profileLoadFailedCallback
```

### SaveManager

struct, size 0x228

```
0x0 long64 m_timeLast
0x8 UIStatusEnum m_uiStatus
0xc SaveStatusEnum m_saveStatus
0x10 SaveManagerMessageTypeEnum m_messageType
0x14 SaveManagerMessageEnum m_messageStatus
0x18 char * m_messageStr
0x1c _func___cdecl_void_int_void_ptr * m_UICallback
0x20 float m_timeDisplayed
0x24 bool m_bSaveLoadsAllowed
0x25 bool m_bProfileLoaded
0x26 bool m_bProfileLoadFailed
0x28 _func___cdecl_void_void_ptr * m_confirmCallback
0x2c void * m_confirmData
0x30 _func___cdecl_void_void_ptr * m_cancelCallback
0x34 void * m_cancelData
0x38 SaveFileType[10] m_saveFileTypeList
0x178 int m_numSaveFileTypes
0x17c uint m_fileNameKey
0x180 char[42] m_fileName
0x1ac SaveFile_ContentData *[10] m_fileData
0x1d4 int m_numPlayers
0x1d8 int m_numAchievements
0x1dc int m_numSaveGames
0x1e0 int m_saveGameSize
0x1e4 float m_minimumTimeDisplay
0x1e8 float m_maximumTimeDisplay
0x1ec UIPropertyLocalStr m_uiText
0x1f0 EnumerationData m_enumerationData
0x1fc bool m_scanComplete
0x200 Array<SaveManager::SavedGameData>[2] m_savedGameData
0x218 int m_savedGameDataIndex
0x21c int m_savedGameDataCheckIndex
0x220 int[2] m_numUserSaves
```

### SavedBasic

struct, size 0x8

```
0x0 uint:8 savedID
0x1 uint:24 shiftedSaveSize
0x4 SavedBasicData info
```

### SavedStreamLayers

struct, size 0xC10

```
0x8 int changesCount
0xc StreamLayerQueueElem[256] changesQueue
0xc0c int numUnits
0xc10 StreamLayerData[0] streamLayerData
```

### Scenario

struct, size 0x10

```
0x0 ScenarioData * m_scenarioData
0x4 uint m_dtpID
0x8 bool m_active
0x9 bool m_load
0xa bool m_completed
0xb bool m_failed
0xc GCPtr<NsScenario> m_NsScenario
```

### Size

struct, size 0x18

```
0x0 int width
0x4 int height
0x8 UTF8String desc
```

### StateBase

struct, size 0x8

```
0x4 MainTracker * m_pTracker
```

### SteamSave

struct, size 0x64

```
0x8 SaveGameRequest m_saveRequest
0x60 SaveFileEnum m_saveFileIndex
```

### StickyID

struct, size 0x10

```
0x0 StickyID_u_0 null
0x8 Symbol varName
0xa schar category
```

### StreamComponent

struct, size 0x20

```
0x10 ushort m_oldStreamUnitID
0x12 ushort m_currentStreamUnitID
0x14 ushort m_birthStreamUnitID
0x16 ushort:1 m_stayInPlayerUnit
0x16 ushort:1 m_doesNotChangeUnits
0x18 Instance * m_instance
```

### StreamComponentManager

struct, size 0x23310

```
0x0 ComponentArray<cdc::StreamComponent,3000> m_componentArray
```

### StreamFocus

struct, size 0x1B0

```
0x0 FocusPoint[8] m_focusPoints
0x180 uint m_numActiveFocusPoints
0x190 Vector3 m_mainUnitFocusPosition
0x1a0 int m_mainUnitID
0x1a4 int m_oldMainUnitID
0x1a8 bool m_bMainUnitChanged
```

### StreamLayerAction

enum

```
kSLAction_None=0
kSLAction_Load=1
kSLAction_Unload=2
kSLAction_Activate=3
kSLAction_Deactivate=4
kSLAction_Hide=5
```

### StreamLayerManager

struct, size 0x3BF4

```
0x0 StreamLayerQueueElem[256] m_changesQueue
0xc00 int m_changesCount
0xc04 StreamLayerQueueElem[256] m_changesBatch
0x1804 int m_batchCount
0x1808 uint m_numUnits
0x180c StreamLayerData[128] m_streamLayerData
0x360c bool[16] m_loadStateCacheValid
0x361c StreamLayerData[16] m_loadStateCache
0x39dc int m_loadStateCacheCount
0x39e0 ImfQueueEntry * m_imfQueue
0x39e4 uint m_numQueuedImfs
0x39e8 StreamWaitRequest[32] m_streamWaitRequests
0x3ae8 uint m_streamWaitRequestCount
0x3aec StreamWaitResult[32] m_streamWaitResults
0x3bec uint m_streamWaitResultCount
0x3bf0 uint m_spawnedInstanceCount
```

### StreamUnit

struct, size 0xE4

```
0x0 int StreamUnitID
0x4 uint scenarioDtpID
0x8 uchar:7 used
0x8 uchar:1 queueIntros
0x9 schar unitHidden
0xa short unitFlags
0xc Level * level
0x10 StreamUnitSOA * pSOA
0x14 char[128] baseAreaName
0x94 ResolveObject * resolveObj
0x98 void * loadData
0x9c float fogNear
0xa0 float fogFar
0xa4 float farPlane
0xa8 uchar fogR
0xa9 uchar fogG
0xaa uchar fogB
0xab uchar fogOverrideFlag
0xac float blendWeight
0xb0 uint FrameCount
0xb4 int draw
0xb8 int drawtime
0xbc GCPtr<cdc::ScriptObject> m_scriptObject
0xc0 RCPtr<cdc::ScriptDtpStructRef> m_scriptDtpStructRef
0xc4 ISceneCellGroup * pCellGroup
0xc8 StreamUnit * pCoreUnit
0xcc ActionGraphInstance * actionGraph
0xd0 StreamLayerStates * activeStreamLayers
0xd4 StreamLayerStates * loadReadyStreamLayers
0xd8 StreamLayerStates * loadedStreamLayers
0xdc DTPNextGenData * m_streamGraphicsData
0xe0 HeightfieldRender * m_pHeightfieldRender
```

### StreamUnitPortal

struct, size 0x100

```
0x0 char[128] tolevelname
0x80 short toSignalID
0x82 short MSignalID
0x84 short streamID
0x86 short streamIndex
0x88 float activeDistance
0x8c StreamUnit * toStreamUnit
0x90 Vector3 min
0xa0 Vector3 max
0xb0 Vector3[4] quad
0xf0 Vector3 normal
```

### Time

struct, size 0x8

```
0x0 long64 m_ticks
```

### TimeDilationManager

struct, size 0x138

```
0x0 TimeDilationRequest[9] m_timeDilationRequests
0xfc uint m_nCurrentRequestIndex
0x100 TimeDilation m_timeDilation
0x108 RampInterpolation m_worldTimeDilation
0x118 RampInterpolation m_worldTimeDilationNoPlayer
0x128 Array<unsigned___int64> m_exemptFromWorldDilationInstances
0x134 bool m_bSkipProcessThisFrame
```

### TimeDilationRequest

struct, size 0x1C

```
0x0 TimeDilationType m_priority
0x4 TimeDilation m_data
0xc bool m_bForceActive
0xd bool m_bRequestIsDirty
0x10 float m_fStartRampTime
0x14 float m_fRampTime
0x18 float m_fActivateTime
```

### TimeDilationType

enum

```
TimeDilationType_Debug=0
TimeDilationType_Pause=1
TimeDilationType_UI=2
TimeDilationType_Cinematic=3
TimeDilationType_MiniCinematic=4
TimeDilationType_ISS=5
TimeDilationType_Script=6
TimeDilationType_StateControl=7
TimeDilationType_Default=8
TimeDilationType_Num_Types=9
```

### TimeManager

struct, size 0x8

```
0x0 GameTrackerBase * m_pGameTracker
0x4 float m_savedTimeMult
```

### TimeMult

struct, size 0x1

```
0x0 bool m_useActualTime
```

### UberObjectComposite

struct, size 0x74

```
0x50 uint m_cookie
0x54 Instance * m_instance
0x58 IntroDataUberObject * m_intro
0x5c uint m_eventMask
0x60 bool m_createdSections
0x64 int m_sectionsIntroUniqueID
0x68 InstanceHandle * m_sectionList
0x6c int m_numSections
0x70 List<UberObjectComposite::JointEntry> m_jointList
```

### UiMenuStatePause

struct, size 0x14B0

```
0x1470 Callback1P<UiMenuStatePause,void,unsigned_int> m_PauseQueueCB
0x1480 Callback2P<UiMenuStatePause,void,int,int> m_ConfirmExitOverwriteCB
0x1490 Callback2P<UiMenuStatePause,void,int,int> m_ReturnToLastSaveCB
0x14a0 float m_UnpauseTimer
0x14a4 bool m_bSelectPressedThisFrame
0x14a8 UnpauseTimerType m_UnpauseTimerType
```

## First used in scripting-ai-debug.md

### AGDebugMenuTriggerNode

struct, size 0x24

```
0x1c bool m_bAddedToDebugMenuManager
0x20 DebugMenuTriggerNode * m_dtpNodeData
```

### AGGetNumberOfPlayers

struct, size 0x28

```
0x24 uint m_counter
```

### AGGetPlayer

struct, size 0x2C

```
0x24 uint m_counter
0x28 uint m_index
```

### AGInput_CheckRequestedInputAction

struct, size 0x38

```
0x20 ActionGraphInstanceHandle m_AGPlayerHandle
0x30 Input_CheckRequestedInputAction * m_dtpNodeData
0x34 uint m_InputActionQueried
```

### AGInstance2ndLocalPlayerIDNode

struct, size 0x20

```
0x1c Instance2ndLocalPlayerIDNode * m_pDtpNodeData
```

### AGInteractiveSequenceToggle

struct, size 0x58

```
0x20 ActionGraphInstanceHandle m_PlayerAGInst
0x30 ActionGraphInstanceHandle m_AnimHostAGInst
0x40 HostedAnimation * m_anim
0x44 InteractiveSequenceToggle * m_dtpNodeData
0x48 Player * m_pPlayer
0x4c Instance * m_hostinstance
0x50 bool m_bCheckForPlayerHostedStateEnabled
0x51 bool m_bCheckForPlayerHostedStateDisabled
```

### AGMessageReceiveNode

struct, size 0x48

```
0x20 ActionGraphInstanceHandle m_AGInstanceHandle
0x30 GlobalEnum m_messageEnum
0x34 Listener * m_listener
0x38 MessageReceiveNode * m_dtp
0x3c bool m_bufferMessages
0x40 AGCircQueue<AGData_Any,16> * m_queue
```

### AGMessageSendNode

struct, size 0x50

```
0x20 AGData_Any m_Data
0x40 GlobalEnum m_messageEnum
0x44 uint m_introUniqueID
0x48 MessageSendNode * m_dtp
0x4c bool m_allSections
```

### AGMessageType

enum

```
kAGMessageType_Init=0
kAGMessageType_Update=1
kAGMessageType_Activate=2
kAGMessageType_PostProcess=3
kAGMessageType_Relocate=4
kAGMessageType_Birth=5
kAGMessageType_TriggerFromNet=6
kAGMessageType_LoadItemSucess=7
kAGMessageType_LoadItemFail=8
```

### AGNPCSetForcedCombatTarget

struct, size 0x48

```
0x20 ActionGraphInstanceHandle m_npcInstanceHandle
0x30 ActionGraphInstanceHandle m_targetInstanceHandle
0x40 NPCSetForcedCombatTargetNode * m_pDtpData
0x44 bool m_useCoverOnTheWay
0x45 bool m_stopAttacking
```

### AGNPCSetForcedInstanceAwareness

struct, size 0x48

```
0x20 ActionGraphInstanceHandle m_npcInstanceHandle
0x30 ActionGraphInstanceHandle m_targetInstanceHandle
0x40 NPCSetForcedInstanceAwarenessNode * m_pDtpData
0x44 bool m_forcedAwarenessEnabled
0x45 bool m_forcePlayerAwareness
```

### AGNodeInputOutputType

enum

```
kAGIOType_Any=0
kAGIOType_Signal=1
kAGIOType_Bool=2
kAGIOType_Int=3
kAGIOType_Float=4
kAGIOType_UInt32=5
kAGIOType_Vector3=6
kAGIOType_Position=7
kAGIOType_String=8
kAGIOType_UInt64=9
kAGIOType_Undefined=10
```

### AGSignalNode

struct, size 0x24

```
0x1c bool m_enabled
0x20 SignalNode * m_dtpNodeData
```

### ActionGraphInstance

struct, size 0x88

```
0x0 ActionGraphInstance * m_next
0x4 ActionGraphInstance * m_prev
0x8 ActionGraphInstance * m_instanceListNext
0xc ActionGraph_MultiQueue m_actionMsgQueue
0x18 ActionGraph_MultiQueue m_actionProcessEachFrameList
0x24 ActionGraph_MultiQueue m_actionPostProcessQueue
0x30 ActionGraphNode * * m_actionNodeList
0x34 Array<dtp::ActionGraph_*> m_dtpDataPtrList
0x40 ActionGraph * m_dtpDataPtr
0x44 int m_actionNodeListSize
0x48 uchar * m_AGInputOutputArrayData
0x4c ActionGraphOutputConnectionSimple * m_AGOutputConnectionArrayData
0x50 int m_introID
0x58 InstanceHandle m_instanceHandle
0x60 int m_unitID
0x64 StreamUnit * m_streamUnit
0x68 int m_recreationCountdown
0x70 ulong64 m_graphID
0x78 ushort m_flags
0x7c uint m_currentNodeNum
0x80 uint m_uProcessCounter
```

### ActionGraphInstanceHandle

struct, size 0x10

```
0x0 uint m_instanceUniqueID
0x8 InstanceHandle instanceHandle
```

### ActionGraphManager

struct, size 0x7C

```
0x0 ActionGraphInstance * m_AGList
0x4 List<ActionGraphInstance_*> m_AdditionalProcessAGList
0x8 HashMap<unsigned_int,AGInstanceNodeBase_*> m_instanceNodeMap
0x1c HashMap<unsigned_int,AGInstanceNodeBase_*> m_introNodeMap
0x30 HashMap<unsigned_int,Instance_*> m_instanceMap
0x44 bool m_bProcessingFlag
0x48 uint m_uProcessCounter
0x4c ushort m_unitLoadRequestCount
0x4e ushort m_unitDumpRequestCount
0x50 ushort[8] m_unitLoadRequest
0x60 ushort[8] m_unitDumpRequest
0x70 uchar * m_AGInputOutputBufferStart
0x74 uchar * m_AGInputOutputBufferPtr
0x78 int m_AGInputOutputBufferUsed
```

### ActionGraphNode

struct, size 0x1C

```
0x4 ActionGraphInput * m_inputs
0x8 ActionGraphOutput * m_outputs
0xc ActionGraphInstance * m_agInstance
0x10 ushort m_flags
0x12 ushort m_queuedCount
0x14 uint m_activeInputs
0x18 ushort m_index
0x1a uchar m_inputs_size
0x1b uchar m_outputs_size
```

### BattleConductor

struct, size 0x1890

```
0x10 BattleConductorSettings * m_pSettings
0x14 uint m_curNavMeshLayerOffset
0x18 uint m_nextNavMeshLayerOffset
0x1c float m_nextNavMeshLayerOffsetTOD
0x20 uint m_nextCallForHelpTime
0x24 uint m_nextObstacleCheckTime
0x28 uint m_nextInvestigateTime
0x30 TargetInfo[8] m_targetInfo
0xd70 CombatantInfo[32] m_squads
0xe70 CombatantInfo[255] m_individuals
0x1668 CombatantInfo[8] m_assaultModeAttackers
0x16a8 uint m_nextAssaultModeAttackerTime
0x16ac ObstacleInfo[32] m_obstacles
0x17ac int m_numSpeedBursts
0x17b0 uint * m_speedBurstTimeTable
0x17b4 float m_dynamicDifficultyLevel
0x17b8 BCSuppressionMode m_suppressionMode
0x17bc EventListener * m_pNpcStatusEventListener
0x17c0 AOEAttackInfo[4] m_aoeAttackRecords
0x1840 HashMap<Instance_*,BattleConductor::SurvivorInfo> m_Survivors
0x1854 int m_MaxIntensity
0x1858 int m_IntensityPerKill
0x185c float m_IntensityDepletePerSecond
0x1860 float m_DamageIntensityMultiplier
0x1864 float m_MaxIntensityKillDistanceSq
0x1868 uint m_NextIntensityDepleteTime
0x1870 Vector3 m_WaveTarget
0x1880 uchar m_numTargets
0x1881 uchar m_numSquads
0x1882 uchar m_numIndividuals
0x1883 uchar m_numObstacles
0x1884 uchar m_numAssaultModeAttackers
0x1885 uchar m_maxNumAssaultModeAttackers
0x1886 bool:1 m_attacksOnPlayerEnabled
0x1886 bool:1 m_settingsOverride
0x1886 bool:1 m_isWaveTargetSet
0x1886 bool:1 m_depletingIntensity
0x1886 bool:1 m_enableIntensity
```

### CineID

struct, size 0x8

```
0x0 uint unit
0x4 uint cine
```

### CinematicHandlerImpl

struct, size 0x190

```
0x8 uchar * mEERingBuffer
0xc int mEERingBufferSize
0x10 int mEERingBufferMask
0x14 int mEERingBufferPlayOffset
0x18 int mEERingBufferWriteOffsetLowerLimit
0x1c int mEERingBufferWriteOffsetUpperLimit
0x20 int mMainUnitID
0x24 int mNumIntros
0x28 int mIntroTableOffset
0x2c int mFrame
0x30 int mFrameCount
0x34 int mFrameSize
0x38 bool mFirstFrame
0x3c float mTimeIn
0x40 float mTimeOut
0x44 int mTransitionIn
0x48 int mTransitionOut
0x4c int mTransitionOut_YawSyncType
0x50 float mTransitionOut_YawCustomDegs
0x54 int mTransitionOut_PitchSyncType
0x58 float mTransitionOut_PitchCustomDegs
0x5c int mAnchorCount
0x60 Anchor * mAnchorTable
0x64 int mSkeletonCount
0x68 Skeleton * mSkeletonTable
0x6c int mCameraCount
0x70 int[8] mCameraChannel
0x90 int mCurrentCameraChannel
0x94 CameraComponent * mCameraComponent
0x98 DummyCameraController * mCameraController
0x9c int mTriggerCount
0xa0 int mTriggerUnitID
0xa4 Trigger * mTriggerTable
0xa8 float mFov
0xb0 Matrix mCinematicToUnitTransform
0xf0 bool mIsCinematicToUnitTransformIdentity
0xf4 int mHeaderSize
0xf8 bool mHeaderValid
0xfc int mFloatChannelCount
0x100 FloatChannel * mFloatChannelTable
0x104 float m_oldFullMediaTime
0x108 float mInterFrameWeight
0x10c bool m_inCameraCut
0x10d bool mIsRunning
0x110 int mCameraUnitId
0x114 bool m_cameraControl
0x115 bool m_restorePositionsPlayer
0x116 bool m_restorePositionsNonPlayer
0x117 bool m_blendOut
0x118 int m_endTriggerID
0x11c float m_blendInterpTime
0x120 float m_blendStartTime
0x124 bool m_useOverridePlayerPosOnExit
0x130 Vector3 m_overridePlayerPos
0x140 Vector3 m_overridePlayerRot
0x150 bool m_clearPlayerMarkupAndJumpTarget
0x151 bool m_allowManualCineCameraReset
0x152 bool m_allowTriggerProcessing
0x154 uchar * m_pBufferPointer
0x158 int m_postHeaderOffset
0x15c IScene * m_scene
0x160 int m_loopStart
0x164 int m_loopEnd
0x168 SeekCineChannelInfo * m_loopStartChannelInfo
0x16c float m_lastMediaTime
0x170 bool m_initialized
0x174 GlobalAnimObject * m_globalAnimObject
0x178 SmoothFunction * m_smoothFunction
0x17c LocalIDResolver * m_localIDResolver
0x180 bool m_changeInventoryState
0x181 bool m_reducedBackbuffer
```

### CombatManager

struct, size 0x6B0

```
0x0 Instance * m_pPlayerInstance
0x4 bool:1 m_bAttackQueued
0x8 Handle<SenseTarget> m_pPrimaryTarget
0xc Handle<SenseTarget> m_pPrevPrimaryTarget
0x10 Handle<SenseTarget> m_CachedLockTarget
0x14 ESenseType m_CachedLockTargetSenseType
0x18 Handle<SenseTarget> m_pMeleeTarget
0x20 InstanceHandle m_pLastAttacker
0x28 uint m_uLastAttackedTime
0x30 InstanceHandle m_lastCloseRangeAttacker
0x38 uint m_uLastCloseAttackedTime
0x3c CombatCameraDataFromWeaponComp m_combatCameraDataFromWeapon
0x50 InstanceHitByMelee[16] m_instanceHitByMeleeRecord
0x350 InstanceHandle m_hLastInstanceHitByMelee
0x358 InstanceHandle m_hLastLastInstanceHitByMelee
0x360 MeleeMove * m_pMeleeMove
0x370 RunningAverage<cdc::Vector3,15> m_targetRunningAvgVelocity
0x490 ProjectileManager m_projectileManager
0x49c uint m_uCombatFlags
0x4a0 uint m_uLastSecTargetChange
0x4a4 float m_fBlockDir
0x4a8 float m_fBlockMag
0x4ac EnumCombatAnimSet m_combatAnimSet
0x4b0 PlayerCombatStatus m_combatStatus
0x4f8 float m_reactiveDodgeTime
0x4fc float m_reactiveDodgeCooldown
0x500 ReactiveDodgeEnum m_reactiveDodgeStatus
0x504 bool:1 m_turnTargetDirInProgress
0x504 bool:1 m_foundLungeTargetUponMeleeEntry
0x504 bool:1 m_bShouldNextAimCamSyncToLastReticleTarget
0x504 bool:1 m_bReactiveDodgeEnabled
0x504 bool:1 m_bProjectileCelebrationEnabled
0x504 bool:1 m_bSnapTargetingRequested
0x504 bool:1 m_bLookAtTargetInstanceRequested
0x504 bool:1 m_CachedLockTargetIsActive
0x508 uint m_fireCounter
0x510 ulong64 m_reactiveDodgeInstanceID
0x518 uint m_nextContactEnemyEventTime
0x520 InstanceHandle m_aimAssistInstance
0x528 InstanceHandle m_aimAttractionBestCantidateInstance
0x530 AimingSystems m_snapTargetData
0x660 uint m_debugDrawTimer
0x664 uint m_nextLoadoutChangeTime
0x668 AutoRopeAttachLoadoutState m_autoSelectRopeAttachLoadoutState
0x66c float m_mouseAccX
0x670 float m_mouseAccY
0x674 AccurateAimData m_accurateAim
```

### DataValue

union, size 0x4

```
0x0 uchar int8Value
0x0 ushort int16Value
0x0 uint int32Value
0x0 schar boolValue
0x0 int intValue
0x0 float floatValue
0x0 void * nativeValue
0x0 char * stringValue
0x0 ScriptType * script
0x0 GCObject * object
0x0 uchar * address
```

### DebugMenuLine

struct, size 0x18

```
0x0 DEBUG_LINE_TYPE type
0x4 int lower
0x8 int upper
0xc char * text
0x10 int * var_address
0x14 int bit_mask
```

### EventType

enum

```
Attach=0
Detach=1
Activate=2
```

### FreeCamMode

struct, size 0x14

```
0x0 int lastDebugMode
0x4 int currentDebugMode
0x8 float cameraShakeScale
0xc FreeCamModeState freeCamState
0x10 FreeCameraController * m_debugController
```

### Function

struct, size 0x1C

```
0x0 Prototype * m_prototype
0x4 uchar m_flags
0x5 uchar m_state
0x6 ushort m_size
0x8 ushort m_align
0xa ushort m_stackSize
0xc SArray<cdc::DataMember> m_locals
0x10 SArray<cdc::StartFunctionInfo> m_startFunctionList
0x14 Code m_code
```

### INPUTACTION

enum

```
INPUTACTION_NONE=0
INPUTACTION_UP=1
INPUTACTION_DOWN=2
INPUTACTION_LEFT=3
INPUTACTION_RIGHT=4
INPUTACTION_DPAD_UP=5
INPUTACTION_DPAD_DOWN=6
INPUTACTION_DPAD_LEFT=7
INPUTACTION_DPAD_RIGHT=8
INPUTACTION_START=9
INPUTACTION_SELECT=10
INPUTACTION_TRIANGLE=11
INPUTACTION_SQUARE=12
INPUTACTION_CIRCLE=13
INPUTACTION_CROSS=14
INPUTACTION_L1=15
INPUTACTION_R1=16
INPUTACTION_L2=17
INPUTACTION_R2=18
INPUTACTION_LT=19
INPUTACTION_RT=20
INPUTACTION_LB=21
INPUTACTION_RB=22
INPUTACTION_ANALOGUEL=23
INPUTACTION_ANALOGUER=24
INPUTACTION_RSTICK_UP=25
INPUTACTION_RSTICK_DOWN=26
INPUTACTION_RSTICK_LEFT=27
INPUTACTION_RSTICK_RIGHT=28
INPUTACTION_Assert_Break=29
INPUTACTION_Assert_Ignore=30
INPUTACTION_Assert_IgnoreAll=31
INPUTACTION_Assert_Dump=32
INPUTACTION_CameraUpDown=33
INPUTACTION_CameraLeftRight=34
INPUTACTION_CameraForward=35
INPUTACTION_CameraBack=36
INPUTACTION_CameraZoomIn=37
INPUTACTION_CameraZoomOut=38
INPUTACTION_CameraTruckLeftRight=39
INPUTACTION_CameraTruckUpDown=40
INPUTACTION_ModelView_NextAnim=41
INPUTACTION_ModelView_PrevAnim=42
INPUTACTION_ModelView_PlayAnim=43
INPUTACTION_ModelView_StepForwardAnim=44
INPUTACTION_ModelView_StepBackAnim=45
INPUTACTION_ModelView_NextObject=46
INPUTACTION_ModelView_PrevObject=47
INPUTACTION_ModelView_ResetRotation=48
INPUTACTION_ModelView_ControlObject=49
INPUTACTION_ModelView_ZoomToObject=50
INPUTACTION_ModelView_ResetCamera=51
INPUTACTION_ModelView_ChangeAnimMode=52
INPUTACTION_ModelView_SwitchSection=53
INPUTACTION_ModelView_CameraDollyIn=54
INPUTACTION_ModelView_CameraDollyOut=55
INPUTACTION_ModelView_CameraLeftRight=56
INPUTACTION_ModelView_CameraUpDown=57
INPUTACTION_ModelView_CameraTruckLeftRight=58
INPUTACTION_ModelView_CameraTruckUpDown=59
INPUTACTION_ModelView_CameraZoomIn=60
INPUTACTION_ModelView_CameraZoomOut=61
INPUTACTION_SceneDebugTool_DpadUp=62
INPUTACTION_SceneDebugTool_DpadDown=63
INPUTACTION_SceneDebugTool_DpadLeft=64
INPUTACTION_SceneDebugTool_DpadRight=65
INPUTACTION_SceneDebugTool_ButtonA=66
INPUTACTION_SceneDebugTool_ButtonB=67
INPUTACTION_SceneDebugTool_ButtonX=68
INPUTACTION_SceneDebugTool_ButtonY=69
INPUTACTION_SceneDebugTool_ButtonLB=70
INPUTACTION_SceneDebugTool_ButtonRB=71
INPUTACTION_MenuUp=72
INPUTACTION_MenuDown=73
INPUTACTION_MenuLeft=74
INPUTACTION_MenuRight=75
INPUTACTION_MenuTens=76
INPUTACTION_MenuHundreds=77
INPUTACTION_MenuThousands=78
INPUTACTION_MenuEngage=79
INPUTACTION_MenuAltEngage=80
INPUTACTION_MenuSelect=81
INPUTACTION_MenuClick=82
INPUTACTION_MenuCancel=83
INPUTACTION_MenuStart=84
INPUTACTION_MenuStep=85
INPUTACTION_MenuEndStep=86
INPUTACTION_MenuCheatButton=87
INPUTACTION_MenuClear=88
INPUTACTION_MenuDelete=89
INPUTACTION_KeyboardMenuUp=90
INPUTACTION_KeyboardMenuDown=91
INPUTACTION_KeyboardMenuLeft=92
INPUTACTION_KeyboardMenuRight=93
INPUTACTION_ProgrammerDebugCircle=94
INPUTACTION_ProgrammerDebugCross=95
INPUTACTION_ProgrammerDebugTriangle=96
INPUTACTION_ProgrammerDebugSquare=97
INPUTACTION_ProgrammerDebugLStickLeft=98
INPUTACTION_ProgrammerDebugLStickRight=99
INPUTACTION_ProgrammerDebugLStickForward=100
INPUTACTION_ProgrammerDebugLStickBack=101
INPUTACTION_ProgrammerDebugDPadUp=102
INPUTACTION_ProgrammerDebugDPadDown=103
INPUTACTION_ProgrammerDebugDPadLeft=104
INPUTACTION_ProgrammerDebugDPadRight=105
INPUTACTION_ProgrammerDebugLT=106
INPUTACTION_ProgrammerDebugLB=107
INPUTACTION_ProgrammerDebugRT=108
INPUTACTION_ProgrammerDebugRB=109
INPUTACTION_Action_ClimbOver=110
INPUTACTION_Action_Crouch=111
INPUTACTION_Action_Crouch_MP=112
INPUTACTION_Action_Crouch_Out_MP=113
INPUTACTION_Action_DropOff=114
INPUTACTION_Action_FastTraversal=115
INPUTACTION_Action_Jump=116
INPUTACTION_Action_Push=117
INPUTACTION_Action_Roll=118
INPUTACTION_Action_Roll_Held=119
INPUTACTION_Action_Sprint=120
INPUTACTION_Action_IntendToJump=121
INPUTACTION_Action_ActiveAttach=122
INPUTACTION_Action_Interact=123
INPUTACTION_Action_Interact_MP=124
INPUTACTION_Action_Interact_MP_Trap=125
INPUTACTION_Action_SavingGrab=126
INPUTACTION_Action_RescueMe=127
INPUTACTION_Action_Revive=128
INPUTACTION_Action_Revive_Enemies=129
INPUTACTION_Action_Suicide=130
INPUTACTION_Action_Suicide_Release=131
INPUTACTION_Action_Multiplayer_Execute=132
INPUTACTION_Action_Multiplayer_Stun=133
INPUTACTION_Action_Multiplayer_Charge=134
INPUTACTION_Action_AxeCling=135
INPUTACTION_Camera_Lookat=136
INPUTACTION_Camera_LookatHeld=137
INPUTACTION_Camera_Reset=138
INPUTACTION_Camera_SnapTargeting=139
INPUTACTION_Camera_SnapTargetingHeld=140
INPUTACTION_Camera_SnapTargetingFlickToNextTarget=141
INPUTACTION_Camera_Aim_LeftRight=142
INPUTACTION_Camera_Aim_UpDown=143
INPUTACTION_Camera_Aim_Rate=144
INPUTACTION_Camera_Aim_Dir=145
INPUTACTION_Camera_ShoulderSwitch=146
INPUTACTION_Camera_ShoulderSwitch_MP=147
INPUTACTION_Camera_GalleryCam_Forward=148
INPUTACTION_Camera_GalleryCam_Back=149
INPUTACTION_Camera_GalleryCam_TruckUpDown=150
INPUTACTION_Camera_GalleryCam_Yaw=151
INPUTACTION_Combat_Melee_Equip=152
INPUTACTION_Combat_Melee_Swing=153
INPUTACTION_Combat_Melee_Parry=154
INPUTACTION_Combat_Melee_Finisher=155
INPUTACTION_Combat_Melee_Riposte=156
INPUTACTION_Combat_Melee_SeizeAttack=157
INPUTACTION_Combat_Melee_Push=158
INPUTACTION_Combat_MeleeAnalogDir=159
INPUTACTION_Combat_MeleeAnalogMag=160
INPUTACTION_Combat_Melee_ButtonlessSeize=161
INPUTACTION_Combat_Seize_A=162
INPUTACTION_Combat_Seize_B=163
INPUTACTION_Combat_Seize_X=164
INPUTACTION_Combat_Seize_Y=165
INPUTACTION_Combat_Seize_Y_Timed=166
INPUTACTION_Combat_WeaponDraw=167
INPUTACTION_Combat_WeaponHolster=168
INPUTACTION_Combat_WeaponHotSwap=169
INPUTACTION_Combat_BowCharge=170
INPUTACTION_Combat_BowPull=171
INPUTACTION_Combat_BowRelax=172
INPUTACTION_Combat_BowRelease=173
INPUTACTION_Combat_BowModeToggle=174
INPUTACTION_Combat_GunFire=175
INPUTACTION_Combat_GunFirePull=176
INPUTACTION_Combat_GunFire_ReloadInterrupt=177
INPUTACTION_Combat_AltGunFire_ReloadInterrupt=178
INPUTACTION_Combat_Reload=179
INPUTACTION_Combat_Reload_Old=180
INPUTACTION_Combat_RangedAimDir=181
INPUTACTION_Combat_RangedAimSpeed=182
INPUTACTION_Combat_ToggleRangedWeapon=183
INPUTACTION_Combat_Evade=184
INPUTACTION_Combat_Evade_Old=185
INPUTACTION_Combat_TargetLock=186
INPUTACTION_Combat_Quick_180=187
INPUTACTION_Combat_AltFire=188
INPUTACTION_Combat_AltFirePressed=189
INPUTACTION_Combat_AltFirePull=190
INPUTACTION_Combat_AltFireRelease=191
INPUTACTION_Combat_Escape_Offense=192
INPUTACTION_Combat_Escape_Defense=193
INPUTACTION_Combat_JumpEscape_Stun=194
INPUTACTION_Combat_JumpEscape_Kill=195
INPUTACTION_Grapple_Throw=196
INPUTACTION_Grapple_Detach=197
INPUTACTION_Grapple_Pull=198
INPUTACTION_Mode_Inventory=199
INPUTACTION_Mode_Map=200
INPUTACTION_Mode_Play=201
INPUTACTION_Mode_Pause=202
INPUTACTION_Mode_RadialSelect=203
INPUTACTION_Mode_Status=204
INPUTACTION_Move_Rate=205
INPUTACTION_Move_Rate_InAir=206
INPUTACTION_Move_Rate_Delta=207
INPUTACTION_Move_Dir_Ground=208
INPUTACTION_Move_Dir_Ground_Locked=209
INPUTACTION_Move_Dir_Wall=210
INPUTACTION_Move_Dir_Markup=211
INPUTACTION_Move_Dir_Markup_Locked=212
INPUTACTION_Move_Dir_Relative=213
INPUTACTION_Move_Dir_3D=214
INPUTACTION_Move_Dir_InAir=215
INPUTACTION_Rope_Climb=216
INPUTACTION_Rope_Swing=217
INPUTACTION_Swim_Dive=218
INPUTACTION_Swim_Forward=219
INPUTACTION_Swim_PitchRate=220
INPUTACTION_Swim_Resurface=221
INPUTACTION_Use_Adrenaline=222
INPUTACTION_Use_Disengage=223
INPUTACTION_Use_Drop=224
INPUTACTION_Use_Engage=225
INPUTACTION_Select_Bow=226
INPUTACTION_Select_Gun=227
INPUTACTION_Select_Melee=228
INPUTACTION_Select_Ammo=229
INPUTACTION_Select_ArrowNormal=230
INPUTACTION_Select_ArrowExplosive=231
INPUTACTION_Select_ArrowFlaming=232
INPUTACTION_Select_ArrowRope=233
INPUTACTION_Select_Weapon_Up=234
INPUTACTION_Select_Weapon_Down=235
INPUTACTION_Select_Weapon_Left=236
INPUTACTION_Select_Weapon_Right=237
INPUTACTION_Enable_BowCharge=238
INPUTACTION_Use_EquipQuickMenu=239
INPUTACTION_Use_Health=240
INPUTACTION_Use_LookAt=241
INPUTACTION_Use_Pickup=242
INPUTACTION_Use_Pull=243
INPUTACTION_Use_Push=244
INPUTACTION_Use_Throw=245
INPUTACTION_Use_ThrowableAim=246
INPUTACTION_Use_Cancel=247
INPUTACTION_Use_Engage_Mash=248
INPUTACTION_Use_RopeArrow=249
INPUTACTION_Use_Ascender=250
INPUTACTION_Use_Pry=251
INPUTACTION_Torch_Equip=252
INPUTACTION_Torch_Use_Begin=253
INPUTACTION_Torch_Use_Hold=254
INPUTACTION_Torch_Use_Release=255
INPUTACTION_Torch_Unequip=256
INPUTACTION_TraumaKit_Equip=257
INPUTACTION_TraumaKit_Use_Begin=258
INPUTACTION_TraumaKit_Use_Hold=259
INPUTACTION_TraumaKit_Use_Release=260
INPUTACTION_Food_Equip=261
INPUTACTION_Food_Use_Begin=262
INPUTACTION_Food_Use_Hold=263
INPUTACTION_Food_Use_Release=264
INPUTACTION_Tutorial_Test_Jump_Left=265
INPUTACTION_Tutorial_Test_Jump_Right=266
INPUTACTION_Tutorial_Menu_Close=267
INPUTACTION_Tutorial_Menu_Continue=268
INPUTACTION_LeftStickX=269
INPUTACTION_LeftStickY=270
INPUTACTION_RightStickX=271
INPUTACTION_RightStickY=272
INPUTACTION_UI_Up=273
INPUTACTION_UI_Up_Held=274
INPUTACTION_UI_Up_RS=275
INPUTACTION_UI_Up_RS_Held=276
INPUTACTION_UI_Down=277
INPUTACTION_UI_Down_Held=278
INPUTACTION_UI_Down_RS=279
INPUTACTION_UI_Down_RS_Held=280
INPUTACTION_UI_Left=281
INPUTACTION_UI_Left_Held=282
INPUTACTION_UI_Left_RS=283
INPUTACTION_UI_Left_RS_Held=284
INPUTACTION_UI_Right=285
INPUTACTION_UI_Right_Held=286
INPUTACTION_UI_Right_RS=287
INPUTACTION_UI_Right_RS_Held=288
INPUTACTION_UI_Select=289
INPUTACTION_UI_Menu_Close=290
INPUTACTION_UI_Menu_Continue=291
INPUTACTION_UI_Play_AudioClip=292
INPUTACTION_UI_ToggleFullscreen=293
INPUTACTION_UI_CharacterProfile=294
INPUTACTION_UI_ToggleTeam=295
INPUTACTION_UI_LB=296
INPUTACTION_UI_RB=297
INPUTACTION_UI_LT=298
INPUTACTION_UI_RT=299
INPUTACTION_UI_X=300
INPUTACTION_UI_Y=301
INPUTACTION_UI_Loadout_Next=302
INPUTACTION_UI_Loadout_Prev=303
INPUTACTION_UI_LStickChanged=304
INPUTACTION_UI_RStickChanged=305
INPUTACTION_Cine_Skip=306
INPUTACTION_Respawn=307
INPUTACTION_Debug_ScreenShot=308
INPUTACTION_Debug_FastForward=309
INPUTACTION_Debug_ToggleMenu=310
INPUTACTION_Debug_ToggleSkew=311
INPUTACTION_Debug_CancelISS=312
INPUTACTION_Debug_CheatActivate=313
INPUTACTION_Test_A=314
INPUTACTION_Test_B=315
INPUTACTION_Test_C=316
INPUTACTION_Test_D=317
INPUTACTION_Prototype_AccurateAimAlt=318
INPUTACTION_Dead_Button=319
INPUTACTION_Npc_Alert=320
INPUTACTION_Npc_Idle=321
INPUTACTION_Npc_Idle_Sync=322
INPUTACTION_Npc_CombatIdle=323
INPUTACTION_Npc_Melee=324
INPUTACTION_Npc_PreferredAttack=325
INPUTACTION_Npc_PreferredAttack_Recovery=326
INPUTACTION_Npc_PreferredAttack_part2=327
INPUTACTION_Npc_PreferredAttack_part2_FollowUp=328
INPUTACTION_Npc_PreferredAttack_Recovery_part2=329
INPUTACTION_Npc_PreferredAttack_part3=330
INPUTACTION_Npc_PreferredAttack_Recovery_part3=331
INPUTACTION_Npc_ReactiveAttack=332
INPUTACTION_Npc_AlternateAttack=333
INPUTACTION_Npc_AlternateAttack_part2=334
INPUTACTION_Npc_AlternateAttack_part3=335
INPUTACTION_Npc_OffscreenAttack=336
INPUTACTION_Npc_ReachDownAttack=337
INPUTACTION_Npc_SeizeAttack=338
INPUTACTION_Npc_DeathSeizeAttack=339
INPUTACTION_Npc_ChargeAttack=340
INPUTACTION_Npc_FlyByAttack=341
INPUTACTION_Npc_FlyByAttackLeft=342
INPUTACTION_Npc_ThrownAttack_Start=343
INPUTACTION_Npc_ThrownAttack_Aim=344
INPUTACTION_Npc_ThrownAttack=345
INPUTACTION_Npc_ThrownReload=346
INPUTACTION_Npc_ThrownAttack_Start_AnimMove=347
INPUTACTION_Npc_ThrownAttack_Aim_AnimMove=348
INPUTACTION_Npc_ThrownAttack_Finish_AnimMove=349
INPUTACTION_Npc_ThrownReload_AnimMove=350
INPUTACTION_Npc_ThrownAttack_Alternate=351
INPUTACTION_Npc_HeroicAttack=352
INPUTACTION_Npc_HeroicAttackPreMove=353
INPUTACTION_Npc_MeleeSeize=354
INPUTACTION_Npc_Parry=355
INPUTACTION_Npc_Block=356
INPUTACTION_Npc_Guard=357
INPUTACTION_Npc_Riposte=358
INPUTACTION_Npc_Stun=359
INPUTACTION_Npc_StunRecover=360
INPUTACTION_Npc_Celebrate=361
INPUTACTION_Npc_Taunt=362
INPUTACTION_Npc_Jump=363
INPUTACTION_Npc_JumpToLedge=364
INPUTACTION_Npc_JumpFromLedge=365
INPUTACTION_Npc_Land=366
INPUTACTION_Npc_MantleUp=367
INPUTACTION_Npc_MantleDown=368
INPUTACTION_Npc_Move=369
INPUTACTION_Npc_Move_Fly=370
INPUTACTION_Npc_Perch=371
INPUTACTION_Npc_Turn=372
INPUTACTION_Npc_Turn_Fly=373
INPUTACTION_Npc_IdleTurn=374
INPUTACTION_Npc_NavHelper=375
INPUTACTION_Npc_Toss_PickupObject=376
INPUTACTION_Npc_Toss_PickupNPC=377
INPUTACTION_Npc_Toss_Throw=378
INPUTACTION_Npc_Toss_PickedUp=379
INPUTACTION_Npc_Spawn_UsingNamedValue=380
INPUTACTION_Npc_Despawn_UsingNamedValue=381
INPUTACTION_Npc_Ground_Search=382
INPUTACTION_Npc_Whistle=383
INPUTACTION_Npc_Hub_Box_Search=384
INPUTACTION_Npc_Spawn_JumpDown=385
INPUTACTION_Npc_ThrowableObject_Pickup=386
INPUTACTION_Npc_ThrowableObject_Throw=387
INPUTACTION_Npc_UsableObject_Push_Stationary=388
INPUTACTION_Npc_UsableObject_Push_Moving=389
INPUTACTION_Npc_UsableObject_ChopDown=390
INPUTACTION_Npc_UsableObject_BreakThrough=391
INPUTACTION_Npc_UsableObject_JumpToDeath=392
INPUTACTION_Npc_UsableObject_KnockOver=393
INPUTACTION_Npc_UsableObject_HostedAnimGraph=394
INPUTACTION_Npc_UsableObject_HostedAnimGraph_IgnoreEvents=395
INPUTACTION_Npc_UsableObject_HostedAnimGraph_NoInterrupts=396
INPUTACTION_Npc_UsableObject_HostedAnimGraph_NoInterruptsNoDeath=397
INPUTACTION_Npc_UsableObject_HostedAnimGraph_NoGoalComplete=398
INPUTACTION_Npc_WayPoint_HostedAnimGraph=399
INPUTACTION_Npc_WolfHowl=400
INPUTACTION_Npc_JumpAttack=401
INPUTACTION_Npc_ReactToEnemy_Generic=402
INPUTACTION_Npc_RangedAttackFromCover_Left=403
INPUTACTION_Npc_RangedAttackFromCover_Right=404
INPUTACTION_Npc_RangedAttackFromCover_Idle=405
INPUTACTION_Npc_RangedAttackFromCover_PeekLeft=406
INPUTACTION_Npc_RangedAttackFromCover_PeekRight=407
INPUTACTION_Npc_PreCombat_2GuardChat_A=408
INPUTACTION_Npc_PreCombat_2GuardChat_B=409
INPUTACTION_Npc_PreCombat_2GuardTraining_A=410
INPUTACTION_Npc_PreCombat_2GuardTraining_B=411
INPUTACTION_Npc_PreCombat_EatCorpse=412
INPUTACTION_Npc_PreCombat_Guard=413
INPUTACTION_Npc_PreCombat_PrepWeapon=414
INPUTACTION_Npc_PreCombat_PolishShield=415
INPUTACTION_Npc_PreCombat_Scavenge_Ground=416
INPUTACTION_Npc_PreCombat_Scavenge_Tower=417
INPUTACTION_Npc_PreCombat_Scavenge_Wall=418
INPUTACTION_Npc_PreCombat_SharpenBlade=419
INPUTACTION_Npc_CoverPoint_Enter=420
INPUTACTION_Npc_CoverPoint_Exit=421
INPUTACTION_Npc_Investigate=422
INPUTACTION_Npc_Investigate_NonCasual=423
INPUTACTION_Npc_Investigate_Reaction=424
INPUTACTION_Npc_Investigate_Reaction_NonCasual=425
INPUTACTION_Npc_CallForHelp=426
INPUTACTION_Npc_PuppetMode=427
INPUTACTION_Npc_Shield_Discard=428
INPUTACTION_Npc_Shield_Discard_Flaming=429
INPUTACTION_Npc_Shield_Pickup=430
INPUTACTION_Npc_DefensiveStance=431
INPUTACTION_Npc_MoveToMover=432
INPUTACTION_Npc_Spawn=433
INPUTACTION_Npc_Spawn_Alternate=434
INPUTACTION_Npc_Spawn_Wall=435
INPUTACTION_Npc_Spawn_Ledge=436
INPUTACTION_Npc_Spawn_Drop=437
INPUTACTION_Npc_Spawn_Window=438
INPUTACTION_NPC_Spawn_FromCover=439
INPUTACTION_Npc_Spawn_AroundCorner_Left=440
INPUTACTION_Npc_Spawn_AroundCorner_Right=441
INPUTACTION_Npc_Spawn_Chasm_Zipline1=442
INPUTACTION_Npc_Spawn_Chasm_Zipline2=443
INPUTACTION_Npc_Spawn_Chasm_Zipline3=444
INPUTACTION_Npc_Spawn_Chasm_Zipline4=445
INPUTACTION_Npc_Spawn_Chasm_Zipline5=446
INPUTACTION_Npc_Spawn_Doorway_Barn_Left=447
INPUTACTION_Npc_Spawn_Doorway_Barn_Left2=448
INPUTACTION_Npc_Spawn_Doorway_Barn_Left3=449
INPUTACTION_Npc_Spawn_Doorway_Barn_Center1=450
INPUTACTION_Npc_Spawn_Doorway_Barn_Center2=451
INPUTACTION_Npc_Spawn_Doorway_Barn_Center3=452
INPUTACTION_Npc_Spawn_Doorway_Barn_Right=453
INPUTACTION_Npc_Spawn_Doorway_Barn_Right2=454
INPUTACTION_Npc_Spawn_Doorway_Barn_Right3=455
INPUTACTION_Npc_Spawn_Onslaught01=456
INPUTACTION_Npc_Spawn_Onslaught02=457
INPUTACTION_Npc_Spawn_Onslaught03=458
INPUTACTION_Npc_Spawn_chBridge_LeftBuilding=459
INPUTACTION_Npc_Spawn_chBridge_Rock01=460
INPUTACTION_Npc_Spawn_chBridge_Rock02=461
INPUTACTION_Npc_Despawn_Ledge=462
INPUTACTION_Turret_Enter=463
INPUTACTION_Turret_Reload=464
INPUTACTION_Turret_Aim=465
INPUTACTION_Turret_WaitToFire=466
INPUTACTION_Turret_FirePrimary=467
INPUTACTION_Turret_FireSecondary=468
INPUTACTION_Turret_Exit=469
INPUTACTION_ObjectInteract_DestroyDoor=470
INPUTACTION_ObjectInteract_DestroyPillar=471
INPUTACTION_ActionGraph_CirclePressed=472
INPUTACTION_ActionGraph_CrossPressed=473
INPUTACTION_ActionGraph_SquarePressed=474
INPUTACTION_ActionGraph_TrianglePressed=475
INPUTACTION_ActionGraph_EscapePressed=476
INPUTACTION_ActionGraph_CircleReleased=477
INPUTACTION_ActionGraph_CrossReleased=478
INPUTACTION_ActionGraph_SquareReleased=479
INPUTACTION_ActionGraph_TriangleReleased=480
INPUTACTION_ActionGraph_LT_Held=481
INPUTACTION_ActionGraph_RT_Held=482
INPUTACTION_GPS_Activate=483
INPUTACTION_GPS_Deactivate=484
INPUTACTION_GPS_SelectHighlightedObject=485
INPUTACTION_GPS_Capture_Begin=486
INPUTACTION_GPS_Capture_Hold=487
INPUTACTION_GPS_Capture_Release=488
INPUTACTION_SI_Activate=489
INPUTACTION_SI_Deactivate=490
INPUTACTION_Multiplayer_TeammateArrows=491
INPUTACTION_Multiplayer_RequestHelp=492
INPUTACTION_Multiplayer_SpectatorMode_Previous=493
INPUTACTION_Multiplayer_SpectatorMode_Next=494
INPUTACTION_Multiplayer_SpectatorMode_ChooseFriendSpawn=495
INPUTACTION_Multiplayer_SpectatorMode_ChooseDefaultSpawn=496
INPUTACTION_Multiplayer_PickupFlag=497
INPUTACTION_Multiplayer_ConsumeFlag=498
INPUTACTION_Multiplayer_Priestess_Empowerment=499
INPUTACTION_Multiplayer_TextChat=500
INPUTACTION_Multiplayer_TextTeamChat=501
INPUTACTION_Multiplayer_VoiceChatSpeak=502
INPUTACTION_Select_Bow_Normal=503
INPUTACTION_Select_Bow_Fire=504
INPUTACTION_Select_Bow_Rope=505
INPUTACTION_Select_Machinegun_Normal=506
INPUTACTION_Select_Machinegun_Nade=507
INPUTACTION_Select_NextWeapon=508
INPUTACTION_Select_PreviousWeapon=509
INPUTACTION_Pc_Move_Left=510
INPUTACTION_Pc_Move_Right=511
INPUTACTION_Pc_Moving_Left=512
INPUTACTION_Pc_Moving_Right=513
INPUTACTION_Pc_Move_Forward=514
INPUTACTION_Pc_Move_Back=515
INPUTACTION_Pc_Moving_Forward=516
INPUTACTION_Mouse_Left=517
INPUTACTION_Mouse_Right=518
INPUTACTION_Mouse_Right_Down=519
INPUTACTION_Mouse_Middle=520
INPUTACTION_PC_Mouse_X=521
INPUTACTION_PC_Mouse_X_Right_Down=522
INPUTACTION_PC_Mouse_Y=523
INPUTACTION_PC_MouseWheel_Up=524
INPUTACTION_PC_MouseWheel_Down=525
INPUTACTION_PC_Mouse_Y_Right_Down=526
INPUTACTION_Select_Weapon_1=527
INPUTACTION_Select_Weapon_2=528
INPUTACTION_Select_Weapon_3=529
INPUTACTION_Select_Weapon_4=530
INPUTACTION_Multiplayer_SpectatorMode_SelectLoadout=531
INPUTACTION_MAX=532
```

### Inputs

struct, size 0xC

```
0x0 char * Min
0x4 char * Max
0x8 char * Integers
```

### InstanceRef

struct, size 0x8

```
0x0 InstanceHandle m_hInstance
```

### LocalPlayer

struct, size 0x14

```
0x0 int identifier
0x4 int gamepadBinding
0x8 LocalPlayerInputMethod inputMethod
0xc LocalPlayerInputMode inputMode
0x10 bool inputMethodChanged
0x11 bool gamepadTypeChanged
```

### MiscInputAction

struct, size 0x28

```
0x1c MiscInputAction * m_dtpNodeData
0x20 bool m_enabled
0x21 bool m_alreadyAssertedAboutDebug
0x24 int m_controller
```

### NativeScriptType

struct, size 0x24

```
0x8 char * m_package
0xc char * m_name
0x10 bool m_concrete
0x11 bool m_needStart
0x14 uint m_size
0x18 uint m_align
0x1c ScriptType * m_type
0x20 bool m_success
```

### NetAI

struct, size 0x2FE0

```
0x2eb0 bool m_bSeenOnStation
0x2eb4 List<unsigned_short> m_transitionList
0x2eb8 NetObjectHandle m_hCurrTarget
0x2ec0 NetObjectHandle m_hBestTarget
0x2ec8 NetObjectHandle m_hUseableObject
0x2ed0 ArrayMap<RakNet::RakNetGUID,bool> m_seenOnStationMap
0x2edc bool m_bHeroAttackEnabled
0x2edd bool m_bDebugMe
0x2ede bool m_bNpcMarkupIsBraced
0x2edf bool m_bUpdateInventory
0x2ee0 ushort m_Npc_Custom_Nav_Helper_Subtype
0x2ee4 OrientMode m_orientMode
0x2ee8 int m_rangedAttackDir
0x2eec bool m_bUpdateUsableObject
0x2ef0 float m_fJumpTotalTimeInAir
0x2ef4 CoverPoint * m_pCoverPoint
0x2ef8 NetAI_TurnAngle m_dsTurnAngle
0x2f10 NetAI_Targeting m_dsTargeting
0x2f30 NetAI_Bools m_dsBools
0x2f44 NetAI_StateControl m_dsStateControl
0x2f60 NetAI_Inventory m_dsInventory
0x2f80 NetAI_NavHelper m_dsNavHelper
0x2f98 NetAI_UsableObject m_dsUsableObject
0x2fb0 NetAI_JumpTotalTimeInAir m_dsJumpTotalTimeInAir
0x2fc4 NetAI_DesiredMoveSpeed m_dsDesiredMoveSpeed
```

### NetInstance

struct, size 0x2EB0

```
0x2bc8 Instance * m_pInstance
0x2bcc bool m_bLoadInitiated
0x2bcd bool m_bLogBirthDataset
0x2bce bool m_bUpdateAnimStateOnLoad
0x2bcf bool m_bCreateDynamicMarkup
0x2bd0 uchar m_UpdateFlags
0x2bd1 bool m_bForceUpdatePos
0x2bd2 bool m_bForceZeroVelocity
0x2be0 Vector3 m_BufferedForcedPos
0x2bf0 List<NetInstance::NetSyncNodeHandle> m_BufferedNetSyncNodes
0x2c00 NetBirth m_dsBirth
0x2c60 NetExPos_DS m_dsExPos
0x2d30 NetExRot_DS m_dsExRot
0x2df0 NetAnimationData m_dsAnimationState
0x2e10 NetDynamicMarkupData m_dsDynamicMarkup
0x2e50 NetPersistentDataArray m_dsPersistentDataArray
0x2e78 NetInstancePlatformInfo m_dsPlatformInfo
```

### NetPCSessionManager

struct, size 0x4E0

```
0x288 char * k_SessionPresenceFormatString
0x28c char * k_SessionPresenceMatchString
0x290 CCallback<NetPCSessionManager,GameRichPresenceJoinRequested_t,0> m_GameRichPresenceJoinRequested
0x2a4 Callback1P<NetPCSessionManager,void,NetTask_*> m_migrateSessionReJoin
0x2b0 Callback1P<NetPCSessionManager,void,NetTask_*> m_migrateSessionRecreate
0x2bc NetTask * m_pRecreateTask
0x2c0 bool m_bPendingMigrateRequest
0x2c8 ulong64 m_pendingMigrateTimeout
0x2d0 bool m_bPendingInvite
0x2d4 vector<std::basic_string<char,std::char_traits<char>,std::allocator<char>_>,std::allocator<std::basic_string<char,std::char_traits<char>,std::allocator<char>_>_>_> m_inviteRequests
0x2e0 ulong64 m_inviteAcceptedHandler
0x2e8 ulong64 m_lobbyMemberStatusReceived
0x2f0 ulong64 m_presenceHandler
0x2f8 vector<UserManagerPC::InfoRequest_*,std::allocator<UserManagerPC::InfoRequest_*>_> m_sessionProductUserIdAccountInfoRequests
0x304 EOS_ProductUserIdDetails * m_pendingInviteFriendID
0x308 NetSessionInfo m_pendingInviteSession
0x4d8 bool m_bUpdateSessionAlreadyRunning
0x4d9 bool m_bUpdateSessionScheduleUpdate
0x4da bool m_bRetrieveStats
```

### NodeEnum

enum

```
NodeEnum_Unknown_BuildError=0
NodeEnum_BattleConductor_ChangeSettings=1
NodeEnum_BattleConductor_Status=2
NodeEnum_BattleConductor_Spawn=3
NodeEnum_BattleConductor_SpawnUsingSpawnPoint=4
NodeEnum_BattleConductor_SpawnNearInstance=5
NodeEnum_BattleConductor_GetNumIndividuals=6
NodeEnum_BattleConductor_EnableAttacksOnPlayer=7
NodeEnum_BattleConductor_EnableCallForHelp=8
NodeEnum_BattleConductor_DespawnNPCs=9
NodeEnum_BattleConductor_FindNpcToDespawn=10
NodeEnum_BattleConductor_ForceNpcAwarenessOfInstance=11
NodeEnum_BattleConductor_GetGroupMembers=12
NodeEnum_BattleConductor_GetClosestEnemy=13
NodeEnum_BattleConductor_GetDynamicDifficulty=14
NodeEnum_BattleConductor_SetDynamicDifficulty=15
NodeEnum_BattleConductor_GetGameDifficulty=16
NodeEnum_BattleConductor_GetNpcTypeCount=17
NodeEnum_BattleConductor_GroupUseCover=18
NodeEnum_BattleConductor_BroadcastSoundEvent=19
NodeEnum_BattleConductor_SetAttackCooldown=20
NodeEnum_BattleConductor_SetIntensity=21
NodeEnum_BattleConductor_AddIntensity=22
NodeEnum_BattleConductor_SetCurrentIntensity=23
NodeEnum_BattleConductor_GetIntensity=24
NodeEnum_BattleConductor_SetWaveTarget=25
NodeEnum_BattleConductor_SetMaxAssaultModeAttackers=26
NodeEnum_BattleConductor_SuppressionControl=27
NodeEnum_Camera_ResourceID=28
NodeEnum_Camera_Shake=29
NodeEnum_Camera_SplineNode=30
NodeEnum_Camera_ChangeOrResetStack=31
NodeEnum_Camera_EnableCategory=32
NodeEnum_Camera_GetCurrentResourceID=33
NodeEnum_Camera_GetCurrentStack=34
NodeEnum_Camera_GetScreenPos=35
NodeEnum_Camera_Is_Facing=36
NodeEnum_Camera_EvaluateCameraSpline=37
NodeEnum_Camera_Switch=38
NodeEnum_Cine_PlayerCineID=39
NodeEnum_Cine_ResourceID=40
NodeEnum_Collection_Array=41
NodeEnum_Collection_Table=42
NodeEnum_Collection_Selector=43
NodeEnum_Color_FromColor=44
NodeEnum_Color_SetColor=45
NodeEnum_Color_ToColor=46
NodeEnum_DebugDraw_Vector=47
NodeEnum_Debug_Assert=48
NodeEnum_Debug_FrameByFrameMode=49
NodeEnum_Debug_SetDebugNpc=50
NodeEnum_DebugMenuTrigger=51
NodeEnum_Draw_DrawParabola=52
NodeEnum_FX_ModifierNode=53
NodeEnum_FX_MigrationNode=54
NodeEnum_FX_WindUnitEnabler=55
NodeEnum_FX_WindUnit=56
NodeEnum_FX_WindMarkup=57
NodeEnum_GameRulesSelfReviveLimit=58
NodeEnum_GameRulesInstance=59
NodeEnum_GameRulesMarker=60
NodeEnum_GameObjective=61
NodeEnum_GameObjectiveNag=62
NodeEnum_GameTutorialStep=63
NodeEnum_NoticeableAction=64
NodeEnum_MultiplayerAdaptation=65
NodeEnum_MultiplayerCollection=66
NodeEnum_Generator_Spawn=67
NodeEnum_Generator_Despawn=68
NodeEnum_Generator_ChangeSettings=69
NodeEnum_Generator_SetSpawnInfo=70
NodeEnum_Generator_Status=71
NodeEnum_Get_Target_Under_Reticle=72
NodeEnum_HuntManager_GiveInstance=73
NodeEnum_HuntManager_HowMany=74
NodeEnum_HuntManager_ScareAndDisable=75
NodeEnum_HuntManager_TakeInstance=76
NodeEnum_Input_AlternateAction=77
NodeEnum_Input_CheckRequestedInputAction=78
NodeEnum_Input_CheckAnyButtonPressed=79
NodeEnum_Input_DisableInputActionTypes=80
NodeEnum_Input_DisableAction=81
NodeEnum_Input_GetAction=82
NodeEnum_Input_IsInputActionEnabled=83
NodeEnum_Input_SetAction=84
NodeEnum_input_sticktoworld=85
NodeEnum_Input_DeviceRouter=86
NodeEnum_Input_StickZone=87
NodeEnum_Input_TimedAction=88
NodeEnum_Input_StickRotateTracker=89
NodeEnum_HealthAndDamage=90
NodeEnum_InstanceNode=91
NodeEnum_InstanceNodeWithInstanceID=92
NodeEnum_InstanceNodeWithUnit=93
NodeEnum_InstanceSectionNode=94
NodeEnum_Instance_AlignToPoint=95
NodeEnum_Instance_AllInRange=96
NodeEnum_Instance_AllSections=97
NodeEnum_Instance_AnimGoalChanged=98
NodeEnum_Instance_BoneParam=99
NodeEnum_Instance_CheckProximityToOtherInstance=100
NodeEnum_Instance_CollisionID=101
NodeEnum_Instance_CollisionRef=102
NodeEnum_Instance_Container=103
NodeEnum_Instance_Coordinates=104
NodeEnum_Instance_DamageData=105
NodeEnum_Instance_DebugName=106
NodeEnum_Instance_DynamicMarkupComponent=107
NodeEnum_Instance_ObjectName=108
NodeEnum_Instance_Destroy=109
NodeEnum_Instance_DrawGroups=110
NodeEnum_Instance_DynamicLight=111
NodeEnum_Instance_FadeOut=112
NodeEnum_Instance_FlagComponent=113
NodeEnum_Instance_SeeThroughComponent=114
NodeEnum_Instance_Flammable=115
NodeEnum_Instance_FlammableProps=116
NodeEnum_Instance_SetFlammableProps=117
NodeEnum_Instance_FX=118
NodeEnum_Instance_GetBBox=119
NodeEnum_Instance_GetPos=120
NodeEnum_Instance_GetOffset=121
NodeEnum_Instance_GetAxis=122
NodeEnum_Instance_GetHeadingToOtherInstance=123
NodeEnum_Instance_GetCharacter=124
NodeEnum_Instance_GetComposite=125
NodeEnum_Instance_GetNetHandle=126
NodeEnum_Instance_NetPlatformAttach=127
NodeEnum_Instance_GetInstanceFromNetHandle=128
NodeEnum_Instance_GetSection=129
NodeEnum_Instance_GetTargetScreenPos=130
NodeEnum_Instance_GetClosestBone=131
NodeEnum_Instance_GetNumberOfPlayersNearby=132
NodeEnum_Instance_GiveBirth=133
NodeEnum_Instance_HealthState=134
NodeEnum_Instance_HideUnhide=135
NodeEnum_Instance_InstanceID=136
NodeEnum_Instance_IsObjectID=137
NodeEnum_Instance_IsPlayerID=138
NodeEnum_Instance_IsValid=139
NodeEnum_Instance_IsDynamicMarkupUsed=140
NodeEnum_Instance_IsAnimGoal=141
NodeEnum_Instance_Is_Facing=142
NodeEnum_Instance_Is_Visible=143
NodeEnum_Instance_KeepAlive=144
NodeEnum_Instance_MaterialSwap=145
NodeEnum_Instance_MaterialSwapCO=146
NodeEnum_Instance_SwapMaterial=147
NodeEnum_Instance_SwapModel=148
NodeEnum_Instance_SwapOutfit=149
NodeEnum_Instance_ManageOutfit=150
NodeEnum_Instance_PlannerObstacle=151
NodeEnum_Instance_PlayAnim=152
NodeEnum_Instance_PlayerID=153
NodeEnum_Instance_1stLocalPlayerID=154
NodeEnum_Instance_2ndLocalPlayerID=155
NodeEnum_Instance_NetSendEvent=156
NodeEnum_Instance_NetSync=157
NodeEnum_Instance_NetSyncPos=158
NodeEnum_Instance_OwnerPlayerID=159
NodeEnum_Instance_MultiPlayerID=160
NodeEnum_Instance_Pos=161
NodeEnum_Instance_ProjectileOwnerNotify=162
NodeEnum_Instance_PushablePullable=163
NodeEnum_Instance_Reset=164
NodeEnum_Instance_SectionList=165
NodeEnum_Instance_Sensible=166
NodeEnum_Instance_SetMaterialParams=167
NodeEnum_Instance_SetModel=168
NodeEnum_Instance_StateControlCondition=169
NodeEnum_Instance_StateControlProperty=170
NodeEnum_Instance_SwitchClothConfig=171
NodeEnum_Instance_ResetCloth=172
NodeEnum_Instance_Target=173
NodeEnum_Instance_Teleport=174
NodeEnum_Instance_UnitInstanceID=175
NodeEnum_Instance_WaitUntilAlive=176
NodeEnum_instance_warpattach=177
NodeEnum_Instance_WarpAttach=178
NodeEnum_instance_warpdetach=179
NodeEnum_Instance_WarpDetach=180
NodeEnum_Instance_EnableAdrenaline=181
NodeEnum_Instance_DisableAdrenaline=182
NodeEnum_Instance_HasAuthority=183
NodeEnum_Instance_GiveAuthority=184
NodeEnum_Instance_HasTrait=185
NodeEnum_Instance_AddTrait=186
NodeEnum_Instance_ConsumableComponent=187
NodeEnum_Instance_HangToZipline=188
NodeEnum_InstanceMarkerPos=189
NodeEnum_Instance_ActivateReticule=190
NodeEnum_IntroNode=191
NodeEnum_Intro_InputPanelCODE=192
NodeEnum_Intro_OutputPanelCODE=193
NodeEnum_InteractiveSequenceToggle=194
NodeEnum_Player_AnimGraphSetGHOST=195
NodeEnum_ObjectNode=196
NodeEnum_ObjectSectionNode=197
NodeEnum_Lighting_LightGroups=198
NodeEnum_Loadout_HasWeaponForItemInLoadout=199
NodeEnum_Log_LogData=200
NodeEnum_Log_PrintData=201
NodeEnum_Log_PrintMultiData=202
NodeEnum_Logic_Any=203
NodeEnum_Logic_Blocker=204
NodeEnum_Logic_BooleanOp=205
NodeEnum_Logic_Condition=206
NodeEnum_Logic_ConditionalRoute=207
NodeEnum_Logic_Hold=208
NodeEnum_Logic_HoldUntilAllInputs=209
NodeEnum_Logic_Not=210
NodeEnum_Logic_Once=211
NodeEnum_Logic_OnChange=212
NodeEnum_Logic_PassThrough=213
NodeEnum_Logic_Route=214
NodeEnum_Logic_Switch=215
NodeEnum_Logic_SwitchSelect=216
NodeEnum_Math_Abs=217
NodeEnum_Math_Sqrt=218
NodeEnum_Math_ArithmeticNumber=219
NodeEnum_Math_AverageWithPrevValues=220
NodeEnum_Math_Clamp=221
NodeEnum_Math_ComparisonAngle=222
NodeEnum_Math_ComparisonInt=223
NodeEnum_Math_ComparisonNumber=224
NodeEnum_Math_ComparisonNumberInRange=225
NodeEnum_Math_Hysteresis=226
NodeEnum_Math_DirToRotation=227
NodeEnum_Math_PerlinNoise=228
NodeEnum_Math_RandomChance=229
NodeEnum_Math_RandomNumber=230
NodeEnum_Math_RandomStickPos=231
NodeEnum_Math_RandomTrigger=232
NodeEnum_Math_RotationToDir=233
NodeEnum_Math_SetBitFlags=234
NodeEnum_Math_SetNumber=235
NodeEnum_Math_SetNumberInt=236
NodeEnum_Math_Trig=237
NodeEnum_Math_UpDownCounter=238
NodeEnum_Math_SpringMassDamper=239
NodeEnum_NPC_AssaultMode=240
NodeEnum_NPC_CallForHelp=241
NodeEnum_NPC_CorpseManager=242
NodeEnum_NPC_CrowNode=243
NodeEnum_NPC_Despawn=244
NodeEnum_NPC_DropHeldObject=245
NodeEnum_NPC_Enable_Barks=246
NodeEnum_NPC_EnableAction=247
NodeEnum_NPC_EnableGoal=248
NodeEnum_NPC_EnableAimEvade=249
NodeEnum_NPC_EnableAltCoverSearches=250
NodeEnum_NPC_EnableAltRangedAttacks=251
NodeEnum_NPC_EnableMeleeAttack=252
NodeEnum_NPC_ForceTargetForNextAttack=253
NodeEnum_NPC_GetCurrentTarget=254
NodeEnum_NPC_GetWeapon=255
NodeEnum_NPC_SetPlanLayer=256
NodeEnum_NPC_SetGroupID=257
NodeEnum_NPC_Incapacitation=258
NodeEnum_NPC_IsAware=259
NodeEnum_NPC_IsGuarding=260
NodeEnum_NPC_Pause=261
NodeEnum_NPC_Planner_CheckGoal=262
NodeEnum_NPC_Planner_Start=263
NodeEnum_NPC_PuppetMode=264
NodeEnum_NPC_SelectAltProjectile=265
NodeEnum_NPC_SetAmbushMode=266
NodeEnum_NPC_SetForcedCombatTarget=267
NodeEnum_NPC_SetForcedFleeTarget=268
NodeEnum_NPC_SetForcedInstanceAwareness=269
NodeEnum_NPC_SetForcedMovementStyle=270
NodeEnum_NPC_SetGoapSettings=271
NodeEnum_NPC_SetGuardMode=272
NodeEnum_NPC_SetLookAtTarget=273
NodeEnum_NPC_SetNextCoverPoint=274
NodeEnum_NPC_SetPathSharingPenalty=275
NodeEnum_NPC_SetRepulsor=276
NodeEnum_NPC_SetSenseCones=277
NodeEnum_NPC_SetTargetOffset=278
NodeEnum_NPC_SetTeam=279
NodeEnum_NPC_SetWaypointSet=280
NodeEnum_NPC_Status=281
NodeEnum_NPC_TeamCheck=282
NodeEnum_NPC_Threaten=283
NodeEnum_NPC_TurretHoldFire=284
NodeEnum_NPC_UseObject=285
NodeEnum_IMF_TerrainGroup=286
NodeEnum_Interp_InterpColor=287
NodeEnum_Interp_InterpFloat=288
NodeEnum_Interp_InterpInt=289
NodeEnum_Interp_InterpVec=290
NodeEnum_Interp_CurveResourceID=291
NodeEnum_Markup_InstanceMarkup=292
NodeEnum_Markup_UnitMarkup=293
NodeEnum_Markup_UnitZipline=294
NodeEnum_Message_Receive=295
NodeEnum_Message_Send=296
NodeEnum_Message_ReceiveCollision=297
NodeEnum_Message_ReceiveDamage=298
NodeEnum_Message_ReceivePushPull=299
NodeEnum_Message_ReceivePlayer=300
NodeEnum_Metrics_BatteryPickedUp=301
NodeEnum_Metrics_TowerCaptured=302
NodeEnum_Metrics_MedkitTracking=303
NodeEnum_Misc_ChapterReplay=304
NodeEnum_Misc_ClearNamedValue=305
NodeEnum_Misc_Comment=306
NodeEnum_Misc_Controller=307
NodeEnum_Misc_EnumValue=308
NodeEnum_Misc_FrameTrigger=309
NodeEnum_Misc_GetAspectRatio=310
NodeEnum_Misc_GetNamedValue=311
NodeEnum_Misc_InputAction=312
NodeEnum_Misc_PadShock=313
NodeEnum_misc_padshock=314
NodeEnum_Misc_PersistentData=315
NodeEnum_Misc_PlayMovie=316
NodeEnum_Misc_Previous=317
NodeEnum_Misc_RegionManager=318
NodeEnum_Misc_Relocate=319
NodeEnum_Misc_Restore=320
NodeEnum_Misc_SetInputActionTracking=321
NodeEnum_misc_setnamedvalue=322
NodeEnum_Misc_SetNamedValue=323
NodeEnum_Misc_SetColor=324
NodeEnum_Misc_Start=325
NodeEnum_Misc_TriggerGroup=326
NodeEnum_Misc_TriggerNextFrame=327
NodeEnum_Misc_UpdateLastCheckpoint=328
NodeEnum_Misc_WaveShake=329
NodeEnum_Misc_InputSwitch=330
NodeEnum_Model_SegmentID=331
NodeEnum_Physics_ApplyPhysics=332
NodeEnum_Physics_GetForceOnBody=333
NodeEnum_Physics_GetWind=334
NodeEnum_Physics_Gravity=335
NodeEnum_Physics_JointCollideConnected=336
NodeEnum_Physics_LineProbe=337
NodeEnum_Physics_Properties=338
NodeEnum_Physics_PseudoJoint=339
NodeEnum_Physics_PseudoJointComp=340
NodeEnum_Physics_CreateJoint=341
NodeEnum_Physics_DestroyJoint=342
NodeEnum_Physics_SetJointMotor=343
NodeEnum_Physics_SetJointLimits=344
NodeEnum_Physics_EnableJointRange=345
NodeEnum_Physics_EnableJointMotor=346
NodeEnum_Physics_JointEvents=347
NodeEnum_Physics_RopeLength=348
NodeEnum_Player_AttachToMarkup=349
NodeEnum_Player_LocalPlayer=350
NodeEnum_Player_Inventory=351
NodeEnum_Player_Seize=352
NodeEnum_Player_HostedOverlayToggle=353
NodeEnum_Player_Ammo=354
NodeEnum_Player_Respawn=355
NodeEnum_Player_SnapToRangedSenseTarget=356
NodeEnum_Player_SnapToCachedTarget=357
NodeEnum_Player_GetSenseTarget=358
NodeEnum_Player_GetProxyInfo=359
NodeEnum_Player_UnitChecks=360
NodeEnum_Player_InstinctMode=361
NodeEnum_Player_DeathOptions=362
NodeEnum_Player_OnSetAnimGoal=363
NodeEnum_Player_AmmoMenuOpen=364
NodeEnum_Player_ProcessSwing=365
NodeEnum_Player_GetNumberOfPlayers=366
NodeEnum_Player_GetPlayer=367
NodeEnum_Player_GetInteraction=368
NodeEnum_Player_GetCoopPlayers=369
NodeEnum_Player_GetTeamID=370
NodeEnum_Player_SetCameraLookAtTarget=371
NodeEnum_Player_SetHeadTrackLookAtTarget=372
NodeEnum_Player_GiveLoot=373
NodeEnum_Player_GiveCollectible=374
NodeEnum_Player_HasCollectible=375
NodeEnum_Player_UnlockContent=376
NodeEnum_Player_HasContentUnlocked=377
NodeEnum_Player_Team=378
NodeEnum_Player_PriestessVIPMode=379
NodeEnum_Player_SEMStats=380
NodeEnum_Player_HasSpawnedOnFriend=381
NodeEnum_Player_MultiplayerFinisher=382
NodeEnum_Player_MultiplayerRevive=383
NodeEnum_Rewards_ChooseCollectible=384
NodeEnum_Rewards_CollectibleUIMessenger=385
NodeEnum_Rewards_CollectibleViewController=386
NodeEnum_Rewards_CollectibleHiddenAreaPos=387
NodeEnum_Rope_VisualOnly=388
NodeEnum_Sound=389
NodeEnum_Sound_Group=390
NodeEnum_Sound_GroupID=391
NodeEnum_Sound_GroupDSP=392
NodeEnum_Sound_Microphone=393
NodeEnum_Sound_Vocal=394
NodeEnum_Sound_VocalFromGroup=395
NodeEnum_Sound_VocalGroupEvent=396
NodeEnum_Sound_VocalCulling=397
NodeEnum_Sound_Conversation=398
NodeEnum_Sound_VocalEnd=399
NodeEnum_Sound_Reverb=400
NodeEnum_Sound_ReverbPreset=401
NodeEnum_Sound_Marker=402
NodeEnum_SpawnManager=403
NodeEnum_Squad_ChangeSurroundAttackSettings=404
NodeEnum_Squad_GetMembers=405
NodeEnum_Squad_GetSize=406
NodeEnum_Squad_SetWaypointSet=407
NodeEnum_Unit_CoverPoint=408
NodeEnum_Unit_CoverPointStatus=409
NodeEnum_Unit_CoverPoint_GetIndex=410
NodeEnum_Unit_SpawnPoint=411
NodeEnum_Unit_JumpHelper=412
NodeEnum_Unit_LightInstance=413
NodeEnum_Unit_Load=414
NodeEnum_Unit_PlannerObstacle=415
NodeEnum_Unit_SetAmbientLight=416
NodeEnum_Unit_TerrainGroup=417
NodeEnum_Unit_Cell=418
NodeEnum_Unit_Portal=419
NodeEnum_Unit_Occluder=420
NodeEnum_Unit_Signal=421
NodeEnum_Unit_UnitID=422
NodeEnum_Unit_Unload=423
NodeEnum_Unit_WaitForStreaming=424
NodeEnum_Unit_StreamLayer=425
NodeEnum_Unit_SetStartUnit=426
NodeEnum_Interact_Set=427
NodeEnum_interact_set=428
NodeEnum_Object_AdvertiseEvent=429
NodeEnum_Object_AdvertiseProfileEnable=430
NodeEnum_Object_AdvertiseRequestStart=431
NodeEnum_Object_AdvertiseRequestStop=432
NodeEnum_Object_ArmorNode=433
NodeEnum_Object_ArmorTransition=434
NodeEnum_Object_CreateJoint=435
NodeEnum_Object_DamageNode=436
NodeEnum_Object_DestroyJoint=437
NodeEnum_object_destruct=438
NodeEnum_Object_Destruct=439
NodeEnum_Object_DisableComponent=440
NodeEnum_Object_DisableJointMotor=441
NodeEnum_Object_DisableJointRange=442
NodeEnum_Object_DisengageLinkJoint=443
NodeEnum_Object_EnableComponent=444
NodeEnum_Object_EnableNPCInteraction=445
NodeEnum_Object_EnableJointMotor=446
NodeEnum_Object_EnableJointRange=447
NodeEnum_Object_EngageLinkJoint=448
NodeEnum_Object_GetComponentProperties=449
NodeEnum_Object_HasComponent=450
NodeEnum_Object_Inputs=451
NodeEnum_Object_InstanceID=452
NodeEnum_object_InstanceID=453
NodeEnum_Object_InteractForceStart=454
NodeEnum_Object_InteractForceEnd=455
NodeEnum_Object_InteractProfileEnable=456
NodeEnum_Object_InteractProfileSetProperties=457
NodeEnum_Object_InteractEvent=458
NodeEnum_Object_InteractCondition=459
NodeEnum_Object_JointForce=460
NodeEnum_Object_MessageReceive=461
NodeEnum_Object_MessageSend=462
NodeEnum_Object_Outputs=463
NodeEnum_Object_RopeLength=464
NodeEnum_Object_SetJointLimits=465
NodeEnum_Object_SetJointMotor=466
NodeEnum_Object_ShardSpawned=467
NodeEnum_Object_SoundPlay=468
NodeEnum_Object_SoundStop=469
NodeEnum_Object_Transition=470
NodeEnum_Object_UnitID=471
NodeEnum_Projectile_SetState=472
NodeEnum_Projectile_Celebration=473
NodeEnum_Instance_ForceProjectileCelebration=474
NodeEnum_Projectile_GetInfo=475
NodeEnum_Render_GraphicsOverride=476
NodeEnum_Render_GraphicsOverridePercent=477
NodeEnum_Render_ReleaseGraphicsOverride=478
NodeEnum_Render_SkydomeID=479
NodeEnum_Render_OverrideShadowSplits=480
NodeEnum_Render_CollectibleRender=481
NodeEnum_Render_CollectibleCameraInfo=482
NodeEnum_Render_RotateCollectibleOnStick=483
NodeEnum_Render_DarknessSIMode=484
NodeEnum_Render_SetHairProfile=485
NodeEnum_Render_SetHairObject=486
NodeEnum_Shake_ResourceID=487
NodeEnum_Spawn_Spawn=488
NodeEnum_spawn_squib=489
NodeEnum_Spawn_Squib=490
NodeEnum_Scaleform_Movie=491
NodeEnum_Scaleform_FunctionCall=492
NodeEnum_Scaleform_GetVariable=493
NodeEnum_Scaleform_SetVariable=494
NodeEnum_Scaleform_MarkerAttach=495
NodeEnum_Scaleform_LocalSpaceAttach=496
NodeEnum_Scaleform_CameraAttach=497
NodeEnum_Scaleform_ActionPrompt=498
NodeEnum_Scaleform_MovieConfig=499
NodeEnum_Scaleform_HUD=500
NodeEnum_Scaleform_UILayer=501
NodeEnum_Scaleform_ImageResourceID=502
NodeEnum_Scaleform_Campsite=503
NodeEnum_Scaleform_CampsiteDataNode=504
NodeEnum_Scaleform_GetMarkerRatio=505
NodeEnum_Scaleform_UIPlusActionPrompt=506
NodeEnum_Scaleform_UIPlusMessagePrompt=507
NodeEnum_Scaleform_UIPlusDangerPrompt=508
NodeEnum_Scaleform_ImageStreamNode=509
NodeEnum_Scaleform_ImageStreamPreloadResource=510
NodeEnum_Scaleform_ImageStreamLoadIntoMovie=511
NodeEnum_Scaleform_GetMovieID=512
NodeEnum_Scaleform_Indicator=513
NodeEnum_Scaleform_Yes_No_Notification=514
NodeEnum_Ui_MenuState=515
NodeEnum_Ui_MenuStateSet=516
NodeEnum_Global_DTP_Override=517
NodeEnum_DLCLicenseCheck=518
NodeEnum_Script_GetVar=519
NodeEnum_Script_SetVar=520
NodeEnum_Script_CallFunction=521
NodeEnum_String_Compare=522
NodeEnum_String_Concatenate=523
NodeEnum_string_setstring=524
NodeEnum_String_SetString=525
NodeEnum_String_LocalString=526
NodeEnum_SurvivalInstinct=527
NodeEnum_SurvivalInstinctSurvey=528
NodeEnum_Time_Delay=529
NodeEnum_Time_FrameDelay=530
NodeEnum_Time_Stopwatch=531
NodeEnum_Freeze_Game=532
NodeEnum_Vector_AddVec=533
NodeEnum_Vector_CrossProduct=534
NodeEnum_Vector_DotProduct=535
NodeEnum_Vector_MagnitudeVec=536
NodeEnum_Vector_NormalizeVec=537
NodeEnum_Vector_ScaleVec=538
NodeEnum_Vector_SetVec=539
NodeEnum_Vector_SubtractVec=540
NodeEnum_Vector_ToVec=541
NodeEnum_Vector_FromVec=542
NodeEnum_Weapon_Fire=543
NodeEnum_Weapon_ChangeLoadout=544
NodeEnum_Weapon_QueryLoadout=545
NodeEnum_Weapon_Ammo=546
NodeEnum_Experience_GiveAward=547
NodeEnum_Experience_GiveXP=548
NodeEnum_Experience_Adrenaline=549
NodeEnum_Experience_AdjustMaxHealth=550
NodeEnum_Experience_LevelUp=551
NodeEnum_Experience_ToggleAutoXpAward=552
NodeEnum_ProgressionRank=553
NodeEnum_GameRules_CurrentScore=554
NodeEnum_GameRules_CurrentModeType=555
NodeEnum_GameRules_CurrentRulesMutator=556
NodeEnum_GameRules_TeamProgression=557
NodeEnum_GameRules=558
NodeEnum_GameRulesPlayerKilledPlayer=559
NodeEnum_GameRules_GetOverridableValue=560
NodeEnum_Station_IsHost=561
NodeEnum_Station_IsClient=562
NodeEnum_Station_IsStandalone=563
NodeEnum_SubGraph=564
NodeEnum_ScriptableNode=565
NodeEnum_Player_IsPlayerFriendly=566
NodeEnum_PC_Benchmark=567
NodeEnum_Platform=568
NodeEnum_Misc_TimeMult=569
NodeEnum_Scaleform_TextPrompt=570
NodeEnum_NumNodeTypes=571
```

### NpcComponent

struct, size 0x10A0

```
0x10 NpcComponentThreat m_threatManager
0x100 NpcComponent * m_pTune
0x104 Instance * m_pInstance
0x108 NpcStateControl * m_pStateControl
0x10c float m_prevSimTime
0x110 NtAiRequestHandle[4] m_requestHandle
0x1f0 INPUTACTION m_requestedActionId
0x1f4 uint m_requestedActionTime
0x1f8 uint m_senseCheckTime
0x200 SenseSystem m_senseSystem
0x2d0 float m_hearingRadiusAdjustment
0x2d4 int m_groupID
0x2d8 GameTeam m_team
0x2e0 InstanceRef m_bestTarget
0x2e8 InstanceRef m_currentTarget
0x2f0 InstanceRef m_investigationTarget
0x2f8 TargetInfo[4] m_targetInfo
0x358 Aggro m_aggro
0x3e0 AimEvadeInfo m_aimEvade
0x3fc ThreateningFinisherStatus m_ThreateningFinisherState
0x400 ReactiveDodgeParam * m_pReactiveDodgeParam
0x404 float m_reactiveDodgeParamTime
0x408 GenericADMDHandle<dtp::CoverPoint> m_coverPoint
0x40c GenericADMDHandle<dtp::CoverPoint> m_nextCoverPoint
0x410 GenericADMDHandle<dtp::CoverPoint> m_lastCoverPoint
0x414 GenericADMDHandle<dtp::CoverPoint> m_guardPoint
0x418 float m_stopGuardingRadius
0x41c float m_stopGuardingAngle
0x420 uint m_stopGuardingTime
0x430 AnimationAI m_animationAi
0x9a0 AnimGraphData * m_animGraphData
0x9a8 InstanceRef m_headTrackTarget
0x9b0 short m_headTrackTargetBone
0x9b2 short m_headTrackTargetMarker
0x9c0 RunningAverage<cdc::Vector3,5> m_clampToPlanneMeshEdgeDir
0xa40 EnumNpcMoverMode m_curMoverMode
0xa44 Mover * m_pMover
0xa48 Mover3D * m_pMover3D
0xa4c Mover3DTune * m_pMover3DTune
0xa50 MoverTune * m_pMoverTune
0xa54 MoverTweak * m_pActiveMoverTweak
0xa60 GotoPosRecord m_gotoPosRecord
0xaa0 GotoPosRecord[1] m_subGotoPosRecords
0xae0 float m_speedMultiplier
0xae4 float m_squadSpeedMultiplier
0xae8 float m_terrainSpeedMultiplier
0xaec float m_AGSpeedMultiplier
0xaf0 GameTimer m_speedBurstTimer
0xafc float m_moverPathSharingPenaltyOverride
0xb00 PlanLayer m_currentPlanLayer
0xb04 ForcedMovementStyle m_forcedMovementStyle
0xb08 GenericADMDHandle<dtp::SpawnPoint> m_despawnPointHandle
0xb0c float m_turnSpeedOverride
0xb10 RateDependentHysteresis<bool> m_playerContactSensor
0xb18 RateDependentHysteresis<bool> m_npcContactSensor
0xb20 RateDependentHysteresis<bool> m_clampedToPlannerMesh
0xb28 uint m_nextGroundStateChangeTime
0xb30 Vector3 m_fallStartPos
0xb40 Vector3 m_shotTargetPos
0xb50 Vector3 m_investigationPos
0xb60 AttackInfo m_attackInfo
0xb88 float m_throwJitterAngle
0xb8c uint m_lastAttackTime
0xb90 uint m_postAttackRunTime
0xb94 float m_postAttackRunSpeedMult
0xb98 BattleConductor_AttackType m_currentAttackType
0xb9c BattleConductor_AttackType m_lastAttackType
0xba0 InstanceRef m_lastFiredProjectile
0xba8 InstanceRef m_nextAttackForcedTarget
0xbb0 int m_lastMeleeAttackIndex
0xbb8 ulong64[3] m_weaponInstanceID
0xbd0 int[3] m_weaponIndex
0xbdc RangedAltAttackOverride m_altRangedAttackOverride
0xbe0 InventoryStateEnum m_currentInventoryState
0xbe4 InventoryStateEnum m_savedInventoryState
0xbe8 UsableObjectInfo[4] m_usableObjects
0xc68 int m_numUsableObjects
0xc6c int m_heldObjectType
0xc70 InstanceRef m_HeldObject
0xc80 Vector3 m_avoidExplosiveDirection
0xc90 RangedTargetOffset m_rangedTargetOffsetInfo
0xcac stateRequestType m_requestStatus
0xcb0 InstanceHitByMelee[8] m_instanceHitByMeleeRecord
0xe30 Instance *[8] m_apInstanceHitByMelee
0xe50 uint[8] m_apInstanceHitByMeleeExpireTime
0xe70 Instance * m_apLastLastInstanceHitByMelee
0xe74 Instance * m_apLastInstanceHitByMelee
0xe78 int m_numRangedAttacks
0xe80 RecentlyDamagedInstanceInfo[4] m_RecentlyDamagedInstances
0xee0 RecentDamageToMeInfo[1] m_RecentDamageToMe
0xef8 InstanceRef m_RecentProjectileAttached
0xf00 MeleeMove * m_pMeleeMove
0xf08 InstanceRef m_bestUsableObject
0xf10 int m_bestUsableObject_Priority
0xf14 EventListener * m_handleEventAnimGoalChanged
0xf18 EventListener * m_handleEventWeaponDraw
0xf1c uint m_activationTime
0xf20 uint m_idleStartTime
0xf24 uint m_lastTossTime
0xf28 uint m_nextAimEvadeCheckTime
0xf2c uint m_nextSeizeTime
0xf30 uint m_highAlertTimeout
0xf34 uint m_coverInvalidatedTime
0xf38 uint m_finisherActiveTime
0xf3c uint m_lastGunshotHeardTime
0xf40 uint m_lastNearbyFriendDeathTime
0xf44 uint m_lastOnCamera
0xf48 uint m_lastOffCamera
0xf4c uint m_birthTime
0xf50 uint m_hitReactSlowdownEndTime
0xf54 uint m_blockedStartTime
0xf58 uint m_suppressionCheckTime
0xf5c uint m_lastTimeSuppressed
0xf60 uint m_forcedSuppressionEndTime
0xf64 uint m_callForHelpExpireTime
0xf68 uint m_lastCallForHelpTime
0xf6c uint m_navMeshCheckTime
0xf70 uint m_incapacitationEndTime
0xf74 uint m_nextTargetEvalTime
0xf78 uint m_timeTargetChanged
0xf7c uint m_timeTargetLost
0xf80 uint m_nextAdvanceToCoverRandomizerCheckTime
0xf84 uint m_lastAllyMovingToCoverTime
0xf88 uint m_lastCoverPointDisabledTime
0xf8c uint m_flankCookieTimeout
0xf90 uint m_nextMeleeAttackTime
0xf94 uint m_nextRangedAttackTime
0xf98 uint m_coverArrivalTime
0xf9c uint m_nextFireCheckTime
0xfa0 uint m_friendInvestigatingNearbyTime
0xfa4 uint m_nextAssaultModeCheckTime
0xfa8 uint m_lastInvestigationEndTime
0xfac uint m_flankingPosTimeout
0xfb0 Vector3 m_flankingPosition
0xfc0 float m_hitPointsForFlee
0xfc8 InstanceRef m_forcedFleeTarget
0xfd0 InstanceRef m_forcedCombatTarget
0xfd8 InstanceRef m_suppressor
0xfe0 InstanceRef m_lastAllyMovingToCover
0xfe8 InstanceRef m_forcedSuppressor
0xff0 uint m_simFrameCount
0xff4 GenericADMDHandle<dtp::WaypointSet> m_waypointSetHandle
0xff8 int m_curWaypoint
0xffc int m_nextPlannedWaypoint
0x1000 int m_lastWaypointReached
0x1004 WaypointMovementType m_waypointMoveType
0x1008 FlyingStatus m_flyingStatus
0x100c float m_previousYaw
0x1010 int m_numStatusNodes
0x1014 AGNpc_Status *[2] m_statusNodes
0x101c void *[3] m_pVisionSenseConeDataOverride
0x1028 InstanceRef m_squad
0x1030 uint m_squadJoinTime
0x1034 int m_squadAttackPosIndex
0x1040 Vector3 m_lastSquadPositionRequest
0x1050 ZigZagForce * m_pForce
0x1054 float m_flightAltitude
0x1058 uint m_denseTerrainSwitchTime
0x105c AssaultModeSetting m_assaultModeType
0x1060 ushort m_weaponObjectID
0x1062 ushort m_weaponAltObjectID
0x1064 ushort m_weaponThrownObjectID
0x1070 Vector3 m_vOldPosForPlannerMeshClamping
0x1080 Vector3 m_vMoverTeleportVelocity
0x1090 float m_lungeDistanceRemaining
0x1094 bool:1 m_dead
0x1094 bool:1 m_needToDespawn
0x1094 bool:1 m_attacking
0x1094 bool:1 m_attackStarted
0x1094 bool:1 m_mobileAttackInProgress
0x1094 bool:1 m_activationRequested
0x1094 bool:1 m_targetInaccessible
0x1094 bool:1 m_hadTarget
0x1095 bool:1 m_moverEnabled
0x1095 bool:1 m_usingMover
0x1095 bool:1 m_mover3DAvailable
0x1095 bool:1 m_mover3DEnabled
0x1095 bool:1 m_mover3DFrozen
0x1095 bool:1 m_stuckWithoutNavMesh
0x1095 bool:1 m_characterProxyEnabled
0x1095 bool:1 m_ballisticsEnabled
0x1096 bool:1 m_inAir
0x1096 bool:1 m_inAirRequest
0x1096 bool:1 m_charging
0x1096 bool:1 m_speedBurstEnabled
0x1096 bool:1 m_chargeAttackEnabled
0x1096 bool:1 m_heldObjectPickedUp
0x1096 bool:1 m_gotPickupSignal
0x1096 bool:1 m_gotThrowSignal
0x1097 bool:1 m_beingPickedUp
0x1097 bool:1 m_paused
0x1097 bool:1 m_guarding
0x1097 bool:1 m_haveGuardPoint
0x1097 bool:1 m_haveNextGuardPoint
0x1097 bool:1 m_leadingSquad
0x1097 bool:1 m_idle
0x1097 bool:1 m_gotDieMessage
0x1098 bool:1 m_simulationStarted
0x1098 bool:1 m_postInitTargetAcquiredMsg
0x1098 bool:1 m_postInitOnNewTargetMsg
0x1098 bool:1 m_threeFrameHack_drawingStarted
0x1098 bool:1 m_threeFrameHack_setInventoryStateCalledFromAG
0x1098 bool:1 m_armored
0x1098 bool:1 m_waypointsForceRun
0x1098 bool:1 m_waypointsForced
0x1099 bool:1 m_waypointSetCompleted
0x1099 bool:1 m_waypointUsageActive
0x1099 bool:1 m_beingGuarded
0x1099 bool:1 m_usingCover
0x1099 bool:1 m_atCover
0x1099 bool:1 m_enableAltCoverSearches
0x1099 bool:1 m_shieldEquipped
0x1099 bool:1 m_shieldDestroyed
0x109a bool:1 m_freeAttackCookie
0x109a bool:1 m_highAlertActive
0x109a bool:1 m_combatActive
0x109a bool:1 m_combatActionPlanActive
0x109a bool:1 m_puppetModeEndValue
0x109a bool:1 m_bIsInPuppetMode
0x109a bool:1 m_ambushMode
0x109a bool:1 m_haveShotTargetPos
0x109b bool:1 m_foundLungeTargetUponMeleeEntry
0x109b bool:1 m_lungeCancelForThisState
0x109b bool:1 m_forceSimpleDespawn
0x109b bool:1 m_nextAttackForcedAltAttack
0x109b bool:1 m_usingTurret
0x109b bool:1 m_bTurretHoldFire
0x109b bool:1 m_okToUseCoverOnTheWaytoInteractiveObject
0x109b bool:1 m_priorVisible
0x109c bool:1 m_haveInvestigationPos
0x109c bool:1 m_strafing
0x109c bool:1 m_useAltJumpHelperFlags
0x109c bool:1 m_useAltObstacleBlockageFlags
0x109c bool:1 m_usingCinematicInventory
0x109c bool:1 m_underSquadControl
0x109c bool:1 m_detachedFromSquad
0x109c bool:1 m_haveNewSquadPositionRequest
0x109d bool:1 m_flyOverGround
0x109d bool:1 m_incapacitated
0x109d bool:1 m_denseTerrain
0x109d bool:1 m_slowSpeed
0x109d bool:1 m_fleeing
0x109d bool:1 m_cleaned
0x109d bool:1 m_clientMotionOverridesTurnAngle
0x109d bool:1 m_weaponsSelected
0x109e bool:1 m_nextCoverisForFlanking
0x109e bool:1 m_suppressed
0x109e bool:1 m_assaultModeActive
0x109e bool:1 m_bestUsableObject_Forced
0x109e bool:1 m_targetSwitchEnabled
0x109e bool:1 m_bBarksEnabled
0x109e bool:1 m_needMoveToMoverInputActionRequest
0x109e bool:1 m_aimEvadeMasterControl
0x109f bool:1 m_bMoverNeedsTeleport
0x109f bool:1 m_fireNearby
0x109f bool:1 m_keepStateUponItemDrop
0x109f bool:1 m_altRangedAttackInProgress
0x109f bool:1 m_strafingEnabled
```

### NpcComponentThreat

struct, size 0xF0

```
0x0 bool mEnabled
0x4 NpcComponent * mpNpcComponent
0x8 ThreatManagerData * mpThreatManagerTuneData
0xc float mDifficultyTweak
0x10 InstanceHandle mRecentThreatInstance
0x18 uint mThreatStateTime
0x1c uint mRecentThreatTime
0x20 uint mBigThreatTime
0x24 uint mRecentThreatInstanceTime
0x28 uint mRecentThreatLocationTime
0x2c uint mProximityThreatTime
0x30 uint mNpcIsAwareOfAThreatTime
0x40 Vector3 mRecentThreatLocation
0x50 float mRecentThreatThreshold
0x54 float mRecentThreatTravel
0x58 float mThreatTravelThisFrame
0x5c float mThreatThresholdThisFrame
0x60 bool mNpcIsWounded
0x61 bool mHeadTrack
0x64 float mAmbientThreat
0x68 float mTransientThreat
0x6c float mThreatChange
0x70 float mThreatChangeRate
0x74 float mCurrentThreatMult
0x78 float mCurrentRadiusMult
0x7c float mCurrentHealthMult
0x80 float mThreatReduction
0x84 float mThreatSensitivity
0x88 ISceneEntity * * mpEntityList
0x8c float mLineOfSightDist
0x90 InstanceHandle[4] mProximityThreatInstance
0xb0 float[4] mProximityThreatDistance
0xc0 float mNearestProximityDist
0xc4 ThreatStateData * mpCurrentThreatState
0xc8 ThreatStateData * mpDesiredThreatState
0xcc uint mTimeForStateChange
0xd0 EventListener * mpThreatenNpcListener
0xd4 EventListener * mpThreatenAnyNpcListener
0xd8 PlannerPhysobData * mpPlannerObstacle
0xdc int mObstacleTrackingIndex
0xe0 uint mTimeOfObstacle
```

### NsScenario

struct, size 0x24

```
0x20 Scenario * m_pScenario
```

### NsTriggerPlaneBase

struct, size 0x4C

```
0x24 uint m_flags
0x28 TriggerInstanceTracker * m_instanceTrackerList
0x2c HashMap<unsigned_int,cdc::Array<AGBaseScriptNode_*>_> m_nodeInfo
0x40 float m_XExtent
0x44 float m_ZExtent
0x48 float m_boundRadius
```

### NsTriggerVolumeBase

struct, size 0xA0

```
0x30 Vector3 m_cachedRotation
0x40 Quat m_cachedQ0
0x50 Quat m_cachedQ1
0x60 uint m_flags
0x64 TriggerInstanceTracker * m_instanceTrackerList
0x68 HashMap<unsigned_int,cdc::Array<AGBaseScriptNode_*>_> m_nodeInfo
0x7c TriggerGroupID m_triggerGroup
0x80 enumtriggershape m_shapeType
0x84 float m_boundRadius
0x88 float m_XExtent
0x8c float m_YExtent
0x90 float m_ZExtent
```

### NtCinematic

struct, size 0x4

```
0x0 _NtCineImpl * m_impl
```

### NtInput

struct, size 0x4

```
0x0 ScriptObject * m_containingScript
```

### NtMultiPlayerData

struct, size 0x8

```
0x4 int * m_pNothing
```

### NtTriggerType

struct, size 0x4

```
0x0 TriggerTypeEnum m_triggerType
```

### NxEpicImpl

struct, size 0x1F8

```
0x4 EpicInitArg m_platformSettings
0xc8 _tagEOS_InitializeOptions m_epicSDKOptions
0xec EOS_PlatformHandle * m_platformHandle
0xf0 EOS_AuthHandle * m_authHandle
0xf4 EOS_ConnectHandle * m_connectHandle
0xf8 EOS_AchievementsHandle * m_achievementHandle
0xfc EOS_StatsHandle * m_statsHandle
0x100 EOS_LeaderboardsHandle * m_leaderboardsHandle
0x104 EOS_FriendsHandle * m_friendsHandle
0x108 EOS_UserInfoHandle * m_userInfoHandle
0x10c EOS_LobbyHandle * m_lobbyHandle
0x110 EOS_PresenceHandle * m_presenceHandle
0x114 EOS_ELoginCredentialType m_loginCredentialType
0x118 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_username
0x130 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_password
0x148 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_epicUserId
0x160 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_epicLocale
0x178 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_epicApp
0x190 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_epicEnv
0x1a8 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_devPort
0x1c0 basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_> m_devCredentials
0x1d8 GameInterface * m_pGameInterface
0x1dc Result m_eResult
0x1e0 ulong64 m_achievementUnlockNotifyId
0x1e8 bool m_bInitialized
0x1e9 bool m_bEnabled
0x1ec CallbackManager m_callbackManager
```

### PlayerCineID

enum

```
PlayerCineID_MalePlayerB=4294967291
PlayerCineID_MalePlayerA=4294967292
PlayerCineID_FemalePlayerB=4294967293
PlayerCineID_FemalePlayerA=4294967294
PlayerCineID_LocalPlayer=4294967295
```

### PlayerFilter

struct, size 0x8

```
0x4 bool m_includeLocalPlayers
0x5 bool m_includeRemotePlayers
0x6 bool m_includeSurvivors
0x7 bool m_includeInvaders
```

### PlayerMoveType

enum

```
kPlayerMoveType_Controlled=0
kPlayerMoveType_Automatic=1
kPlayerMoveType_Ride=2
kPlayerMoveType_Unexpected=3
kPlayerMoveType_Animated=4
kPlayerMoveType_Network=5
kPlayerMoveType_Scripted=6
kPlayerMoveType_CineEnd=7
kPlayerMoveType_MAX=8
```

### RunnableManager

struct, size 0x208

```
0x0 char[256] m_runnableName
0x100 char[256] m_oldRunnable
0x200 ResolveObject * m_resolveObject
0x204 Runnable * m_runnableData
```

### ScriptExec

struct, size 0x14

```
0x8 float m_waitTime
0xc SList<cdc::GCChild<cdc::ScriptSequence>_> m_seq
0x10 SList<cdc::ScriptExec::Scope_*> m_scope
```

### ScriptManager

struct, size 0x64

```
0x8 uint m_config
0xc ArrayMap<cdc::Symbol,cdc::Package_*> m_packages
0x18 HashMap<cdc::ScriptSymbol,cdc::ArrayMap<cdc::ScriptSymbol,cdc::RCPtr<cdc::NativeScriptType>_>_> m_scriptTypeMap
0x2c RCPtr<cdc::NativeScriptType> m_defNativeScript
0x30 RCPtr<cdc::NativeScriptType> m_defNativeType
0x34 HashSet<cdc::RCPtr<cdc::ScriptThread>_> m_threads
0x48 HashSet<cdc::ScriptObject_*> m_objects
0x5c uint m_lockCounter
0x60 List<cdc::GCHandle<cdc::ScriptObject>_> m_destructList
```

### ScriptObject

struct, size 0x1C

```
0x8 RCPtr<cdc::ScriptType> m_scriptType
0xc uchar * m_instance
0x10 SList<cdc::GCChild<cdc::ScriptSequence>_> m_sequences
0x14 ScriptExpansion * m_expand
0x18 bool m_updatingSequences
0x19 bool m_destructRequested
0x1a bool m_isRefreshing
```

### ScriptType

struct, size 0x20

```
0x8 ScriptTypeStreamData * m_streamData
0xc NativeScriptType * m_native
0x10 SList<cdc::ScriptObject_*> m_objects
0x14 SList<cdc::ScriptType_*> m_dependents
0x18 bool m_garbage
0x19 bool m_loaded
0x1c uint m_resourceID
```

### SenseSystem

struct, size 0xD0

```
0x10 InstanceRef m_lastSensed
0x18 bool:1 m_initialized
0x18 bool:1 m_sensible
0x18 bool:1 m_testSensibleInstancesOnly
0x18 bool:1 m_ignoreLOS
0x20 InstanceRef m_owner
0x28 _func___cdecl_bool_Instance_ptr_PhysicsGeometry_ptr_Instance_ptr * m_checkFuncPtr
0x2c _func___cdecl_void_Instance_ptr_Instance_ptr_EnumSensoryType_short_bool_bool * m_addFuncPtr
0x30 Vector3 m_collisionBoxLo
0x40 Vector3 m_collisionBoxHi
0x50 uint m_lastSensibleTestTime
0x60 Matrix m_ownerTransform
0xa0 Array<SenSys::SenseInfoData> m_senses
0xac Array<SenSys::SensoryInput1> m_inputs
0xb8 Array<InstanceRef> m_forcedInputs
0xc4 bool m_enabled
```

### System

struct, size 0x4

```
0x0 HWND__ * m_hWND
```

### TargetInfo

struct, size 0x1A8

```
0x0 InstanceRef m_target
0x8 uint m_lastAttackTime
0x10 AttackInfo[17] m_attackInfo
0x120 uchar m_numAttackers
0x128 AttackerInfo[8] m_attackers
```

### UserDataComponent

struct, size 0x18

```
0x10 Instance * m_instance
0x14 InstanceUserData * m_extraData
```

### VolumeResult

enum

```
kOutsideVolume=0
kInsideVolume=1
kEnterVolume=2
kExitVolume=3
```

## First used in networking.md

### AnimationAI

struct, size 0x570

```
0x0 Vector3 m_landingPos
0x10 AnimMode m_animMode
0x14 NpcComponent * m_pNpcComp
0x18 AnimTune * m_pkAnimTune
0x20 MoverRec m_curMoverRec
0x90 float m_curTime
0x94 float m_turnAngleDeg
0x98 float m_turnRate
0x9c float m_oldHeading
0xa0 bool m_orientModeCanBeOverridden
0xa4 CornerData[2] m_cornersOutArray
0xe4 int m_numCorners
0xe8 float m_timeOfNextCornerUpdate
0xec float m_timeAtLastCorner
0xf0 Matrix m_mSyncDest
0x130 float m_fSyncFinalOrientRadius
0x134 int m_curSpeedHistoryIndex
0x138 SpeedHistoryEntry[4] m_speedHistory
0x158 float m_curAcceleration
0x15c bool:1 m_usingMover
0x15c bool:1 m_inStrafe
0x15c bool:1 m_getMoverGetsInst
0x15c bool:1 m_justFinishedTurn
0x15c bool:1 m_groundFollow
0x15c bool:1 m_animGraphGoalComplete
0x15c bool:1 m_codeGoalComplete
0x15c bool:1 m_animFragmentComplete
0x15d bool:1 m_animLoopReached
0x15d bool:1 m_bJumpTimerActive
0x15d bool:1 m_bPlayingCustomLinkJump
0x15d bool:1 m_bRequiresTeleportAfterInstanceMove
0x15d bool:1 m_bHeadTrackingActive
0x15d bool:1 m_bUseSmoothRide
0x15d bool:1 m_bAnimationSync
0x160 Vector3 m_vel
0x170 Vector3 m_oldPos
0x180 Vector3 m_oldOrientToPos
0x190 Vector3 m_clientMotionCustomOrientPos
0x1a0 float m_rollAngle
0x1a4 float m_jumpLandTime
0x1b0 NpcMarkupRec m_attachedMarkupRec
0x1e0 NpcMarkupRec m_jumpTargetMarkupRec
0x210 NpcMarkupSequenceCursor m_markupSequence
0x22c float m_jumpToMarkupTimer
0x230 bool m_bAnimationDrivesMovement
0x240 Vector3 m_vNextMarkupSegmentStart
0x250 uint m_nNextMarkupSegment
0x260 RunningAverage<cdc::Vector3,5> m_runningAvgVelocity
0x2e0 NpcMotionControl m_motionControl
0x530 SmoothRideState m_smoothRide
0x550 int m_turnRateHistoryIndex
0x554 float[4] m_turnRateHistory
```

### AuthenticationManager

struct, size 0x8

```
0x4 IOnlineAuthentication * m_onlineAuthentication
```

### CSteamAPIContext

struct, size 0x54

```
0x0 ISteamClient * m_pSteamClient
0x4 ISteamUser * m_pSteamUser
0x8 ISteamFriends * m_pSteamFriends
0xc ISteamUtils * m_pSteamUtils
0x10 ISteamMatchmaking * m_pSteamMatchmaking
0x14 ISteamUserStats * m_pSteamUserStats
0x18 ISteamApps * m_pSteamApps
0x1c ISteamMatchmakingServers * m_pSteamMatchmakingServers
0x20 ISteamNetworking * m_pSteamNetworking
0x24 ISteamRemoteStorage * m_pSteamRemoteStorage
0x28 ISteamScreenshots * m_pSteamScreenshots
0x2c ISteamHTTP * m_pSteamHTTP
0x30 ISteamController * m_pController
0x34 ISteamUGC * m_pSteamUGC
0x38 ISteamAppList * m_pSteamAppList
0x3c ISteamMusic * m_pSteamMusic
0x40 ISteamMusicRemote * m_pSteamMusicRemote
0x44 ISteamHTMLSurface * m_pSteamHTMLSurface
0x48 ISteamInventory * m_pSteamInventory
0x4c ISteamVideo * m_pSteamVideo
0x50 ISteamParentalSettings * m_pSteamParentalSettings
```

### ConnectRakNetMeshTask

struct, size 0x70

```
0x40 GameTimer m_OverallTaskTimer
0x4c bool m_bSessionIsFull
0x50 DebugInfo m_debugInfo
0x58 bool m_isCancelled
0x5c uint m_connectionRetries
0x60 uint m_connectionTimeoutMS
0x64 Array<ConnectRakNetMeshTask::MemberPeerInfo> m_peerAddresses
```

### ConnectionGraph2

struct, size 0x1C

```
0xc OrderedList<RakNet::RakNetGUID,RakNet::ConnectionGraph2::RemoteSystem_*,&public:_static_int___cdecl_RakNet::ConnectionGraph2::RemoteSystemComp(RakNet::RakNetGUID_const_&,RakNet::ConnectionGraph2::RemoteSystem_*_const_&)> remoteSystems
0x18 bool autoProcessNewConnections
```

### ConnectionPeer

struct, size 0x20

```
0x0 EOS_ProductUserIdDetails * m_userId
0x8 Timer m_disconnectTimer
```

### CriticalSection

struct, size 0x30

```
0x10 _RTL_CRITICAL_SECTION m_criticalSection
```

### EpicSocketLayer

struct, size 0xA0

```
0x10 CriticalSection m_cs
0x40 deque<EpicSocketLayer::Packet,std::allocator<EpicSocketLayer::Packet>_> m_recvPackets
0x54 deque<EpicSocketLayer::Packet,std::allocator<EpicSocketLayer::Packet>_> m_sendPackets
0x68 SyncEvent m_sendComplete
0x6c bool m_bRaknetActive
0x70 ulong m_mainthreadId
0x74 map<unsigned_int,EpicSocketLayer::ConnectionPeer,std::less<unsigned_int>,std::allocator<std::pair<unsigned_int_const_,EpicSocketLayer::ConnectionPeer>_>_> m_registeredUsers
0x7c int m_localUserId
0x80 SystemAddress m_localAddress
0x98 ulong64 m_connectRequestHandler
```

### FullyConnectedMesh2

struct, size 0x78

```
0x10 ulong64 startupTime
0x18 bool autoParticipateConnections
0x1c uint totalConnectionCount
0x20 long64 ourFCMGuid
0x28 List<RakNet::FullyConnectedMesh2::FCM2Participant> fcm2ParticipantList
0x38 RakNetGUID lastPushedHost
0x48 RakNetGUID hostRakNetGuid
0x58 long64 hostFCM2Guid
0x60 RakString connectionPassword
0x64 bool connectOnNewRemoteConnections
0x68 List<RakNet::FullyConnectedMesh2::VerifiedJoinInProgress_*> joinsInProgress
```

### GameFlow

struct, size 0x6C

```
0x0 int m_versionMajor
0x4 int m_versionMinor
0x8 GlobalMultiplayerSettings m_globalMultiplayerSettings
0x30 uint m_numRules
0x34 RulesItem * m_gameRulesList
0x38 uint m_numMaps
0x3c MapItem * m_gameMapsList
0x40 uint m_numCampsites
0x44 Campsite * m_campsitesList
0x48 uint m_numUnitMaps
0x4c MapData * m_unitMaps
0x50 uint m_numMapRegion
0x54 MapRegionData * m_mapRegions
0x58 uint m_numCorpseGroups
0x5c CorpseGroup * m_corpseGroupList
0x60 uint m_numGameModes
0x64 GameMode * m_gameModesList
0x68 uint m_numRegions
0x6c RegionData[0] m_regionList
```

### GameModeType

enum

```
GameModeType_SinglePlayer_CoreGame=0
GameModeType_SinglePlayer_Challenge=1
GameModeType_Multiplayer_Versus=2
GameModeType_Multiplayer_Campaign=3
GameModeType_Multiplayer_VersusCampaign=4
GameModeType_Multiplayer_QueenOfTheHill=5
GameModeType_Multiplayer_RelicHunt=6
GameModeType_Multiplayer_Conquest=7
GameModeType_Multiplayer_Defender=8
GameModeType_Multiplayer_Hunter=9
GameModeType_Multiplayer_CryForHelp=10
GameModeType_Multiplayer_FreeForAll=11
GameModeType_Multiplayer_VIP=12
GameModeType_Multiplayer_Common=13
GameModeType_Max=14
```

### GameRuleCoop

struct, size 0x18

```
0x4 bool m_coopGameRuleEnabled
0x5 bool m_useTeamDeathLimit
0x6 bool m_rewardHasChanged
0x8 uint m_teamDeathLimit
0xc GameTimer m_Timer
```

### GameRulesComponent

struct, size 0x4DC

```
0x0 GeneralRules m_generalRules
0x40 uint m_overrideListCount
0x44 OverrideableValue * m_overrideList
0x48 TimedGameplay m_timedGameplay
0x64 uint m_teamDeathLimit
0x68 uint m_selfReviveInitialChances
0x6c PointTracker m_pointTracker
0xb8 UnlikelyAlliance m_unlikelyAlliance
0xc8 QueenOfTheHill m_queenOfTheHill
0x188 Superdude m_superdude
0x18c Respawn m_respawn
0x1ac TeamElimination m_teamElimination
0x1b8 bool m_timedGameplayEnabled
0x1b9 bool m_coopGameRuleEnabled
0x1ba bool m_selfReviveLimitEnabled
0x1bb bool m_pointTrackerEnabled
0x1bc bool m_unlikelyAllianceEnabled
0x1bd bool m_queenOfTheHillEnabled
0x1be bool m_superdudeEnabled
0x1c0 uint m_superdudeEnabledOverrideable
0x1c4 bool m_respawnEnabled
0x1c5 bool m_teamEliminationEnabled
0x1c6 bool m_useTeamDeathLimit
0x1c8 RulesMutators m_gameRulesMutators
0x1d0 NoticeableActionInfo m_noticeableActionInfo
0x4a0 MultiplayerAdaptation m_multiplayerAdaptation
0x4a8 ActionGraph m_multiplayerAdaptationAG
```

### GameRulesManager

struct, size 0x90

```
0x0 NetObjectHandle m_iNetHandle
0x8 Array<GameRule_*> m_gameRulesArray
0x14 GameRulesComponent * m_CompData
0x18 uint m_iNumRound
0x1c uint m_iNumTeamVictoriesNeeded
0x20 uint m_iNumEndRoundTimer
0x24 uint m_iCurrentRuleObjectIdx
0x28 NetGameTimer m_Timer
0x38 bool m_bGameRulesChanged
0x39 bool m_bAllowTeamplay
0x3a bool m_bAllowSnapTargeting
0x3b bool m_bAllowAimAssist
0x3c bool m_bAllowFinishing
0x3d bool m_bSkipCountdown
0x40 uint m_iDBNDHealthPoints
0x44 bool m_bAllowSpawnOnFriend
0x48 float m_fSpawnOnFriendHealthPercentNeeded
0x4c uint m_iTimeBeforeForcingRespawn
0x50 bool m_bResetScoreEachRound
0x51 bool m_bUseScoreAsDefaultWinningCondition
0x52 bool m_bHasFinalRoundVote
0x54 GameRulesState m_eCurrentState
0x58 GameRulesState m_eNextState
0x5c RulesSwitchType m_eRuleSwitchType
0x60 RulesSelectionType m_eRuleSelectionType
0x64 Callback2P<GameRulesManager,void,dtp::SessionEvent,void_*> m_SessionCallback
0x70 GameRuleTimedGameplay * m_RuleTimedGameplay
0x74 GameRulePointTracker * m_RulePointTracker
0x78 GameRuleQueenOfTheHill * m_RuleQueenOfTheHill
0x7c GameRuleCoop * m_RuleCoop
0x80 GameRuleUnlikelyAlliance * m_RuleUnlikelyAlliance
0x84 GameRuleRespawn * m_RuleRespawn
0x88 GameRuleTeamElimination * m_RuleTeamElimination
0x8c GameRuleSuperdude * m_RuleSuperdude
```

### NetAnimationData

struct, size 0x18

```
0x10 uchar m_State
0x11 uchar m_Type
0x12 uchar m_RefID
0x14 float m_elapsedTime
```

### NetBirth

struct, size 0x60

```
0x10 schar m_birthFlags
0x11 schar m_sectionIndex
0x14 uint m_sectionsAlive
0x18 int m_introUniqID
0x1c int m_objectUniqID
0x20 int m_streamUnitID
0x30 Vector3 m_birthPos
0x40 Quat m_birthRot
0x50 NetObjectHandle m_parentHandle
```

### NetCheckpointManager

struct, size 0x1A0

```
0x30 HashMap<int,NetCheckpointManager::PlayerInfo> m_playerInfoMap
0x44 char[128] m_playerInfoMapSourceUnitName
0xc4 uint m_playerInfoMapSourceUnitLevelDataChecksum
0xc8 Array<dtp::Intro_const_*> m_validPlayerIntroArray
0xd4 HashMap<dtp::Intro_const_*,NetCheckpointManager::IntroInfo> m_introInfoMap
0xe8 TeamCheckpoint[13] m_teamCheckpoint
0x184 RespawnPositionSelector * m_selectionAlgorithm
0x188 RespawnPositionSelectionParameters m_selectionParameters
```

### NetComLayer

struct, size 0x16A0

```
0x8 CallbackBase1P<void,bool> * m_RakSessionJoinCallback
0xc CallbackBase0P<void> * m_RakSessionLeaveCallback
0x10 StopState m_stopState
0x18 ulong64 m_lastDispatchTime
0x20 bool m_canUseRakNet
0x24 SocketDescriptor m_RakNetSocketDescriptor
0x60 CDCNetworkIdManager m_networkIdManager
0x1070 RakPeerInterface * m_rakPeer
0x1078 FullyConnectedMesh2 m_FullyConnectedMesh
0x10f0 ConnectionGraph2 m_ConnectionGraph
0x1110 ReplicaManager3Sample m_replicaManager
0x1550 RPC4 m_rakRPC
```

### NetComponent

struct, size 0x2BE0

```
0x2bc8 NetComponentOwner m_ComponentOwner
```

### NetComponentOwner

struct, size 0x18

```
0x10 NetObjectHandle m_Handle
```

### NetConsumableComponent

struct, size 0x2C10

```
0x2be0 NetConsumableData ds_ConsumableData
```

### NetDataSet

struct, size 0x10

```
0x4 NetObject * m_pOwner
0x8 BitStream * m_pBitStream
0xc short m_timestamp
0xe BitFields m_bitfields
```

### NetDestructibleComponent

struct, size 0x2C00

```
0x2be0 NetDestructibleComponentState mDestructibleState
```

### NetDynamicMarkupData

struct, size 0x40

```
0x10 uchar m_bEnabled
0x20 Vector3 m_vEndPosition
0x30 NetObjectHandle m_iTrackingHandle
```

### NetExPos_DS

struct, size 0xD0

```
0x10 float k_maxSpeed
0x20 Vector3 m_prevTrueVel
0x30 Vector3 m_intervalPos
0x40 Vector3 m_prevTruePos
0x50 Vector3 m_currTruePos
0x60 Vector3 m_publishPos
0x70 Vector3 m_publishVel
0x80 float m_timeSinceLastCycle
0x90 Vector3 m_initialPos
0xa0 Vector3 m_prevExPos
0xb0 Vector3 m_currExPos
0xc0 float m_timeSinceReceiving
0xc8 NetObjectHandle m_hOwner
```

### NetExRot_DS

struct, size 0xC0

```
0x10 float m_prevAlpha
0x20 Quat m_intervalQ
0x30 Quat m_prevTrueQ
0x40 Quat m_currTrueQ
0x50 Quat m_publishQ
0x60 Vector3 m_publishAxis
0x70 float m_publishBeta
0x74 float m_timeSinceLastCycle
0x80 Quat m_initQ
0x90 Quat m_prevExQ
0xa0 Quat m_currExQ
0xb0 float m_timeSinceReceiving
```

### NetFXComponent

struct, size 0x2C10

```
0x2be0 bool m_bFadeStateChanged
0x2be8 NetFadeState m_FadeState
```

### NetFlagComponent

struct, size 0x2BF8

```
0x2be0 NetFlagData ds_FlagData
```

### NetFlammableComponent

struct, size 0x2C00

```
0x2be0 NetFlammableComponentData mFlammableData
```

### NetGame

struct, size 0x2EA8

```
0x2bc8 NetGameInfo m_dsInfo
0x2bcc VariableDeltaSerializer variableDeltaSerializer
0x2d04 int m_numLoginsInProgress
0x2d08 NetCheckpointManager m_checkpointManager
```

### NetGameRuleCoop

struct, size 0x14

```
0x10 schar m_iCurrentTeamDeath
```

### NetGameRules

struct, size 0x2D30

```
0x2bc8 NetGameRulesOverrides ds_Overrides
0x2be8 NetGameRulesGeneral ds_General
0x2c18 NetGameRulesStateInfo ds_StateInfo
0x2c30 NetGameRuleTimedGameplay ds_TimedGameplayRule
0x2c60 NetGameRuleCoop ds_CoopGameRule
0x2c74 NetGameRuleUnlikelyAlliance ds_UnlikelyAllianceRule
0x2c8c NetGameRulePendingRespawn ds_PendingRespawn
0x2ca8 NetGameRuleStalledRespawn ds_StalledRespawn
0x2cc4 NetGameRuleVIPRespawn ds_VIPRespawnRule
0x2ce8 NetGameRulePointTracker ds_PointTrackerRule
0x2d08 NetGameRuleSuperdude ds_SuperdudeRule
0x2d28 NetObjectHandle m_previousSuperdudeHandle
```

### NetHealthComponent

struct, size 0x2C30

```
0x2be0 NetHealthComponentData m_Data
0x2c10 NetHealthArmor m_dsArmor
```

### NetInSightSensors

struct, size 0x2BF0

```
0x2bc8 NetInSightSensorArray m_dsSensor
0x2be8 bool m_bCallUpdate
```

### NetInstancePlatformInfo

struct, size 0x30

```
0x10 schar m_Segment
0x18 NetObjectHandle m_PlatformHandle
0x20 NetVector3 m_vOffset
0x2c bool m_bReceivedNewData
```

### NetInteractComponent

struct, size 0x2C10

```
0x2be0 bool m_dirty
0x2be8 NetInteractComponentData m_Data
```

### NetInventory

struct, size 0x2C68

```
0x2bc8 NetInventoryArray m_Items
0x2bf8 NetInventoryCurrent m_CurrentItem
0x2c10 NetInventoryData m_Data
0x2c28 NetInventoryAmmoArray m_AmmoArray
0x2c58 bool m_bInitialized
0x2c59 bool m_bChanged
0x2c5a bool m_bUpdateAmmo
0x2c5b bool m_bChangeCurrentItem
0x2c5c bool m_bMultiplayerLoadoutLoaded
0x2c60 List<NetInventory::GivenItem> m_givenItemsList
```

### NetLootComponent

struct, size 0x2C08

```
0x2be0 NetLootData ds_LootData
```

### NetManager

struct, size 0x90

```
0x40 NetGame * m_pNetGame
0x44 uint m_TaskIDTracker
0x48 NetTaskList m_TaskList
0x50 NetTaskList m_OrderedTaskList
0x58 NetTaskList m_ProcessedTaskList
0x60 NetTaskConsumer m_TaskConsumer
0x6c uint m_MigratingObjectCount
0x70 Callback1P<NetManager,void,NetTask_*> m_GrantRoomOwner
0x80 RakNetGUID m_targetStationHandle
```

### NetMarkupManager

struct, size 0x2BF8

```
0x2bc8 NetMarkupArray m_dsMarkupStateArray
0x2bf0 bool m_bUpdateRequired
0x2bf1 bool m_bApplyNetDataQueued
```

### NetObject

struct, size 0x2BC8

```
0x2b98 HashMap<unsigned___int64,int> m_connectionsToNewDuplica
0x2bac Array<NetDataSet_*> m_dataSets
0x2bb8 bool m_bStaticConstruction
0x2bb9 bool m_bInitialized
0x2bba bool m_bMarkedForDelete
0x2bbc NetRole m_netRole
0x2bc0 List<cdc::BaseNetRMCContext_*> m_RMCContextList
```

### NetPCSessionState_LoadLevel

struct, size 0x28

```
0x24 bool m_HasStartedSession
```

### NetPersistentDataArray

struct, size 0x28

```
0x10 Array<NetPersistentNodeData> m_Vec
0x20 NetObjectHandle m_hOwner
```

### NetPlayerInfo

struct, size 0x3238

```
0x2bc8 CSteamID m_LocalUserUid
0x2bd0 Callback2P<NetPlayerInfo,void,cdc::BaseNetRMCContext_*,bool> m_SetAverageSessionRTTCallback
0x2bdc bool m_bRetryComputeAverageSessionRTTOnFault
0x2be0 NetOwner m_dsOwner
0x2c40 NetPlayerInfoData m_dsData
0x2c80 NetPlayerInfoStats m_dsStats
0x3068 NetPlayerInfoAlliance m_dsAlliance
0x30b8 NetPlayerInfoFlagsData m_dsFlags
0x30d4 NetPlayerInfoStates m_dsStates
0x30e8 NetAdaptations m_dsAdaptations
0x3110 NetPlayerGlickoRanking m_dsPlayerRanking
0x312c Callback2P<NetPlayerInfo,void,cdc::BaseNetRMCContext_*,unsigned_short> m_SetPlayerInfoDataCallback
0x3138 Callback2P<NetPlayerInfo,void,cdc::BaseNetRMCContext_*,bool> m_SetSessionStateOpCB
0x3144 Callback2P<NetPlayerInfo,void,cdc::BaseNetRMCContext_*,bool> m_SetConnectionQualityCallback
0x3150 bool m_bRetryComputeConnectionQualityOnFault
0x3154 NetPlayerInactivity m_NetPlayerInactivity
0x31c0 PlayerInfo * m_PlayerInfo
0x31c4 NetPlayer * m_NetPlayer
0x31c8 NetPlayerPreferences * m_NetPlayerPreferences
0x31cc int m_birthUnitID
0x31d0 int m_birthObjID
0x31d4 bool m_bIsLocalQueen
0x31d5 bool m_bIsLocalQueenEmpowered
0x31d6 bool m_bIsTalking
0x31d7 bool m_bRetrySetSessionStateOnFault
0x31d8 ulong64 m_InactivityDelay
0x31e0 GameTimer m_CheckInactivityTimer
0x31ec GameTimer m_PopupTimer
0x31f8 uint m_TimeLeftInSec
0x3200 ulong64 m_InactivityPopupDelay
0x3208 int m_InactivityPopup
0x3210 ulong64 m_InitialInactivityTime
0x3218 CSteamID m_dummyUserUid
0x3220 List<NetPlayerInfo::PendingFlagRequest> m_PendingFlagRequests
0x3224 bool m_ProcessPendingFlagRequests
0x3228 uint m_NextFlagRequestID
0x322c Callback2P<NetPlayerInfo,void,cdc::BaseNetRMCContext_*,bool> m_SetFlagCallback
```

### NetPlayerPreferences

struct, size 0x2D58

```
0x2bc8 NetPlayerLoadout m_dsLoadout
0x2c00 NetPreferredCharacter m_dsCharacters
0x2c18 NetPlayerMpStats m_dsMpStats
0x2d08 NetPreferredTeam m_dsTeam
0x2d20 NetPlayerInfoHandle m_netPlayerInfoHandle
0x2d38 int m_iOldPrimaryGripUpgrade
0x2d3c int m_iOldPrimaryBarrelUpgrade
0x2d40 int m_iOldSecondaryGripUpgrade
0x2d44 int m_iOldSecondaryBarrelUpgrade
0x2d48 int m_iOldBoosterTrait
0x2d4c int m_iOldRelicTrait
0x2d50 bool m_bRefreshLoadoutNeeded
```

### NetProjectileComponent

struct, size 0x2C60

```
0x2be0 bool bProjectileAttachmentUpdated
0x2be1 bool bProjectileDataUpdated
0x2be8 NetProjectileData ds_ProjectileData
0x2c18 NetProjectileAttachmentData ds_ProjectileAttachmentData
```

### NetRole

enum

```
NET_ROLE_DUPLICATION_MASTER=0
NET_ROLE_DUPLICA=1
NET_ROLE_PENDING=2
```

### NetSectionData

struct, size 0x18

```
0x0 bool m_bSyncPos
0x1 bool m_bSyncPosX
0x2 bool m_bSyncPosY
0x3 bool m_bSyncPosZ
0x4 bool m_bAllowLocalPos
0x5 bool m_bSyncRot
0x6 bool m_bSyncRotX
0x7 bool m_bSyncRotY
0x8 bool m_bSyncRotZ
0x9 bool m_bAllowLocalRot
0xa bool m_bSyncAnim
0xc float m_fSyncAnimTime
0x10 float m_fSyncAnimCorrectionFactor
0x14 bool m_bSyncPlatformAttach
```

### NetSeize

struct, size 0x2C08

```
0x2bc8 int m_lastReceivedInput
0x2bcc float m_previousMeter
0x2bd0 Instance * m_pAttacker
0x2bd4 Instance * m_pDefender
0x2bd8 CharacterSC_SeizeActorData * m_pSeizeAttackerData
0x2bdc CharacterSC_SeizeActorData * m_pSeizeDefenderData
0x2be0 CharacterSC_SeizeSessionData * m_pSeizeSessionData
0x2be4 bool m_bPointersSet
0x2be8 NetSeizeData m_data
```

### NetSessionCom

struct, size 0x2CF8

```
0x2bc8 Callback2P<NetSessionCom,void,cdc::BaseNetRMCContext_*,bool> m_RequestNextStepOpCB
0x2bd4 NetSessionComInfo m_SessionInfo
0x2be8 NetSessionComData m_SessionData
0x2cc8 NetSessionComRequest m_SessionRequests
0x2ce8 List<RakNet::RakNetGUID> m_pendingStationsToKill
0x2cec bool m_UpdateStationRequests
0x2ced bool m_ProcessPendingRequests
0x2cee bool m_AskforNextStep
0x2cf0 ushort m_CompletedState
```

### NetSessionFlow

struct, size 0x18

```
0x4 <unnamed-type-m_syncProcess> m_syncProcess
0x14 NetSessionManager * m_pSessionManager
```

### NetSessionManager

struct, size 0x288

```
0x40 ulong64 m_SessionStartTime
0x48 bool m_bIsOwnerOfSessionCreateTime
0x4c NetSessionInfoArray m_SearchResults
0x58 NetSessionInfo m_SessionInfo
0x228 NetInviteController m_InviteController
0x238 bool m_bInviteWaitingOnDialogs
0x239 bool m_bInviteWaitingOnMainMenuUnit
0x23a bool m_bIsMigratedSessionHost
0x23b bool m_bSessionLostNotified
0x23c NetSessionFlow m_SessionFlow
0x254 NetSessionDiscoveryProtocol * m_pSessionDiscovery
0x258 NetTeamAssignmentStrategy * m_pTeamAssignmentStrategy
0x25c EventListener * m_endOfRoundListener
0x260 EventListener * m_endOfLevelListener
0x264 int m_DisconnectionMsgId
0x268 Callback2P<NetSessionManager,void,int,int> m_LeaveSessionQueryResultCB
0x274 Callback2P<NetSessionManager,void,int,int> m_partnerLeftCB
0x280 int m_MigrationMsgId
```

### NetSessionManagerBase

struct, size 0x40

```
0x8 PrivateData m_PrivateData
0x28 NetSessionCom * m_pSessionCom
0x2c Array<cdc::SessionEventCallback_*> m_SessionEventCallbacks
0x38 Queue<cdc::SessionEventData,cdc::List<cdc::SessionEventData>_> m_SessionEventQueue
0x3c bool m_IsSessionEventFiring
```

### NetSessionStateBaseSearch

struct, size 0x208

```
0xc Callback0P<NetSessionStateBaseSearch,void> m_GameOptionsCB
0x18 SessionSearchParams m_SessionSearchParams
0x1f0 uint m_SearchStartTime
0x1f4 bool m_WaitingForSearch
0x1f8 vector<NetSessionInfo,std::allocator<NetSessionInfo>_> m_SearchResults
0x204 bool m_IsCancelled
```

### NetSessionState_Lobby

struct, size 0x50

```
0x10 NetGameTimer m_countdownTimer
0x20 NetGameTimer m_mapVoteCountdownTimer
0x30 NetGameTimer m_internalTimer
0x40 Callback2P<NetSessionState_Lobby,void,dtp::SessionEvent,void_*> m_SessionCallback
0x4c bool m_HaveComputedConnectionQuality
```

### NetSessionState_SessionCreate

struct, size 0x34

```
0xc StartupSequence m_StartupSequence
0x10 Callback2P<NetSessionState_SessionCreate,void,dtp::SessionEvent,void_*> m_SessionCallback
0x1c GameTeam m_netTeam
0x20 GameModeType m_PreviousGameMode
0x24 bool m_IsCancelled
0x28 Callback0P<NetSessionState_SessionCreate,void> m_GameOptionsCB
```

### NetStateCreatingPC

struct, size 0x44

```
0x34 Callback1P<NetStateCreatingPC,void,NetTask_*> m_CreateCallback
0x40 NetTask * m_pCreateTask
```

### NetStateJoiningPC

struct, size 0xB8

```
0x94 HashMap<unsigned___int64,RakNet::SystemAddress> m_steamToHostAddresses
0xa8 Callback1P<NetStateJoiningPC,void,NetTask_*> m_JoinCallback
0xb4 NetTask * m_pJoinTask
```

### NetStateLeavingPC

struct, size 0x280

```
0x98 Callback1P<NetStateLeavingPC,void,NetTask_*> m_SessionEndCallback
0xa4 bool m_WaitForSessionDeletion
0xa8 NetTask * m_pLeaveTask
0xb0 NetSessionInfo m_sessionToLeave
```

### NetWeaponComponent

struct, size 0x2C50

```
0x2be0 bool m_bLateCreateProjectile
0x2be4 int m_iProjectileID
0x2be8 int m_iProjectileSection
0x2bf0 NetObjectHandle m_iHitHandle
0x2c00 Vector3 m_vPosition
0x2c10 bool b_LoadoutInitialized
0x2c18 NetWeaponAmmo m_SelectedAmmo
0x2c38 NetWeaponHeatLevel m_dsHeatLevel
```

### Packet

struct, size 0x38

```
0x0 SystemAddress systemAddress
0x18 RakNetGUID guid
0x28 uint length
0x2c uint bitSize
0x30 uchar * data
0x34 bool deleteData
0x35 bool wasGeneratedLocally
```

### PluginInterface2

struct, size 0xC

```
0x4 RakPeerInterface * rakPeerInterface
0x8 TCPInterface * tcpInterface
```

### RPC4

struct, size 0x150

```
0xc Hash<RakNet::RakString,RakNet::RPC4::LocalSlot_*,256,&public:_static_unsigned_long___cdecl_RakNet::RakString::ToInteger(RakNet::RakString_const_&)> localSlots
0x14 Hash<RakNet::RakString,void_(__cdecl*)(RakNet::BitStream_*,RakNet::Packet_*),64,&public:_static_unsigned_long___cdecl_RakNet::RakString::ToInteger(RakNet::RakString_const_&)> registeredNonblockingFunctions
0x1c Hash<RakNet::RakString,void_(__cdecl*)(RakNet::BitStream_*,RakNet::BitStream_*,RakNet::Packet_*),64,&public:_static_unsigned_long___cdecl_RakNet::RakString::ToInteger(RakNet::RakString_const_&)> registeredBlockingFunctions
0x24 OrderedList<unsigned_char,RakNet::RPC4::LocalCallback_*,&public:_static_int___cdecl_RakNet::RPC4::LocalCallbackComp(unsigned_char_const_&,RakNet::RPC4::LocalCallback_*_const_&)> localCallbacks
0x30 BitStream blockingReturnValue
0x144 bool gotBlockingReturnValue
0x148 uint nextSlotRegistrationCount
0x14c bool interruptSignal
```

### RakNetGUID

struct, size 0x10

```
0x0 ulong64 g
0x8 ushort systemIndex
```

### RakPeer

struct, size 0x5E0

```
0x8 bool endThreads
0x9 bool isMainLoopThreadActive
0xa bool occasionalPing
0xc uint maximumNumberOfPeers
0x10 uint maximumIncomingConnections
0x14 BitStream offlinePingResponse
0x128 char[256] incomingPassword
0x228 uchar incomingPasswordLength
0x22c RemoteSystemStruct * remoteSystemList
0x230 RemoteSystemStruct * * activeSystemList
0x234 uint activeSystemListSize
0x238 RemoteSystemIndex * * remoteSystemLookup
0x23c MemoryPool<RakNet::RemoteSystemIndex> remoteSystemIndexPool
0x250 SimpleMutex[2] rakPeerMutexes
0x280 bool updateCycleIsRunning
0x284 uint bytesSentPerSecond
0x288 uint bytesReceivedPerSecond
0x28c uint validationInteger
0x290 SimpleMutex incomingQueueMutex
0x2a8 SimpleMutex banListMutex
0x2c0 List<RakNet::RakPeer::BanStruct_*> banList
0x2cc List<RakNet::PluginInterface2_*> pluginListTS
0x2d8 List<RakNet::PluginInterface2_*> pluginListNTS
0x2e4 Queue<RakNet::RakPeer::RequestedConnectionStruct_*> requestedConnectionQueue
0x2f4 SimpleMutex requestedConnectionQueueMutex
0x30c ThreadsafeAllocatingQueue<RakNet::RakPeer::BufferedCommandStruct> bufferedCommands
0x360 Queue<RakNet::RNS2RecvStruct_*> bufferedPacketsFreePool
0x370 SimpleMutex bufferedPacketsFreePoolMutex
0x388 Queue<RakNet::RNS2RecvStruct_*> bufferedPacketsQueue
0x398 SimpleMutex bufferedPacketsQueueMutex
0x3b0 ThreadsafeAllocatingQueue<RakNet::RakPeer::SocketQueryOutput> socketQueryOutput
0x404 SimpleMutex securityExceptionMutex
0x41c int defaultMTUSize
0x420 bool trackFrequencyTable
0x424 List<RakNet::RakNetSocket2_*> socketList
0x430 BitStream * replyFromTargetBS
0x434 SystemAddress replyFromTargetPlayer
0x448 bool replyFromTargetBroadcast
0x44c uint defaultTimeoutTime
0x450 RakNetGUID myGuid
0x460 uint maxOutgoingBPS
0x464 bool allowConnectionResponseIPMigration
0x468 SystemAddress firstExternalID
0x47c int splitMessageProgressInterval
0x480 uint unreliableTimeout
0x484 _func___cdecl_bool_RNS2RecvStruct_ptr * incomingDatagramEventHandler
0x488 List<RakNet::RakString> securityExceptionList
0x494 SystemAddress[10] ipList
0x55c bool allowInternalRouting
0x560 _func___cdecl_void_RakPeerInterface_ptr_void_ptr * userUpdateThreadPtr
0x564 void * userUpdateThreadData
0x568 SignaledEvent quitAndDataEvents
0x56c bool limitConnectionFrequencyFromTheSameIP
0x570 SimpleMutex packetAllocationPoolMutex
0x588 MemoryPool<RakNet::Packet> packetAllocationPool
0x59c SimpleMutex packetReturnMutex
0x5b4 Queue<RakNet::Packet_*> packetReturnQueue
0x5c4 SimpleMutex sendReceiptSerialMutex
0x5dc uint sendReceiptSerial
```

### Replica3

struct, size 0x2B98

```
0x20 RakNetGUID creatingSystemGUID
0x30 RakNetGUID deletingSystemGUID
0x40 ReplicaManager3 * replicaManager
0x44 LastSerializationResultBS lastSentSerialization
0x2b8c bool forceSendUntilNextUpdate
0x2b90 LastSerializationResult * lsr
0x2b94 bool m_bQueuedForSerialization
```

### ReplicaManager3

struct, size 0x440

```
0xc PRO defaultSendParameters
0x20 ulong64 autoSerializeInterval
0x28 ulong64 lastAutoSerializeOccurance
0x30 bool autoCreateConnections
0x31 bool autoDestroyConnections
0x34 Replica3 * currentlyDeallocatingReplica
0x38 RM3World *[255] worldsArray
0x434 List<RakNet::ReplicaManager3::RM3World_*> worldsList
```

### SyncAnim

struct, size 0x14

```
0x0 AnimReference TR9ProtoSyncAnimHostAnimRef
0x4 AnimReference TR9ProtoSyncAnimTargetAnimRef
0x8 char * TR9ProtoSyncAnimTargetAnimName
0xc float TR9ProtoSyncAnimRange
0x10 float TR9ProtoSyncAnimTargetTime
```

### SystemAddress

struct, size 0x14

```
0x0 <unnamed-type-address> address
0x10 ushort debugPort
0x12 ushort systemIndex
```

### Timer

struct, size 0x18

```
0x0 bool m_running
0x8 long64 m_elapsed
0x10 SystemTimer m_ticks
```

### UiMenuStateMainMenu

struct, size 0x18E0

```
0x1470 Callback2P<UiMenuStateMainMenu,void,int,int> m_PartyInDifferentTitleCB
0x1480 Callback2P<UiMenuStateMainMenu,void,int,int> m_dialogCB
0x1490 Callback2P<UiMenuStateMainMenu,void,cdc::cdcOL::RequestResult,cdc::OLRequest_*> mInfocastCallback
0x14a0 char[1024] m_pInfocastMsg
0x18a0 bool m_bHasSaveAvailable
0x18a1 bool m_bHasEntered
0x18a8 CCallback<UiMenuStateMainMenu,PersonaStateChange_t,0> m_friendStateUpdate
0x18c0 bool m_bConnectedToSteam
0x18c1 bool m_bConnectedToSquare
0x18c4 int m_authenticateEOSUser_msg
0x18c8 Callback2P<UiMenuStateMainMenu,void,int,int> m_authenticateEOSUserCB
```

### UserManagerPC

struct, size 0x118

```
0x28 ulong64 m_loginStatusChangedId
0x30 ulong64 m_loginConnectStatusChangedId
0x38 ulong64 m_loginConnectAuthExpired
0x40 ulong64 m_presenceChanged
0x48 Callback2P<UserManagerPC,void,int,int> m_onLoginFail
0x54 int m_olLoginCallback
0x58 int m_steamFriendsOnline
0x5c vector<EOS_EpicAccountIdDetails_*,std::allocator<EOS_EpicAccountIdDetails_*>_> m_epicFriendsOnline
0x68 UserLoginResult[1] m_loginResult
0x88 vector<UserManagerPC::InfoRequest_*,std::allocator<UserManagerPC::InfoRequest_*>_> m_productUserIdAccountInfosRequests
0x94 bool m_bReactToGoingOffline
0x95 bool m_bConnectedToPlatformServers
0x96 bool m_bDidInitialConnectionCheck
0x97 bool m_bDidInitialSE_ConnectionCheck
0x98 bool m_bInitialSE_ConnectionCheckSucceed
0x99 bool m_bConnectedToSE_Servers
0x9c SteamEpicAuthState m_steamepicAuthState
0xa0 basic_string<char,std::char_traits<char>,std::allocator<char>_> m_steamEpicTicketData
0xb8 bool m_requestEOSAuthenticate
0xc0 function<void___cdecl(bool)> m_onEOSAuthenticationCompleteCB
0xe8 Callback1P<UserManagerPC,void,NetTask_*> m_QoSCB
0xf8 Timer m_qosTimer
0x110 NetQoServiceLookupTask * m_pQosLookupTask
```

## First used in ui-render-loader.md

### CommonRenderDevice

struct, size 0x1790

```
0x18 TransientHeapAllocator * m_pMainFrameHeap
0x1c TransientHeapAllocator * m_pFlushFrameHeap
0x20 TransientHeapAllocator m_instanceDataFrameHeap
0x44 float m_modelLODBias
0x48 float m_modelLODScale
0x4c bool m_isInFrame
0x4d bool m_isInCapture
0x4e bool m_isInFlush
0x4f bool m_isInScene
0x50 bool m_isMainThreadInFlush
0x54 float m_frameTimeDelta
0x58 float m_frameTimeDeltaFlush
0x5c uint m_currentTime
0x60 uint m_frameIndex
0x64 uint m_frameIndexFlush
0x68 uint m_numSplitShadowMaps
0x6c float[4] m_pssmDistances
0x7c CommonScene * m_pCurrentSceneFlush
0x80 CommonScene * m_pCurrentSceneCapture
0x84 uint m_nextSceneId
0x88 CommonLightManager * m_pLightManager
0x8c bool m_geometryIsVisible
0x8d bool m_geometryInPartition
0x90 RenderGlobalState m_baseGlobalState
0x210 RenderExternalResource * m_pFirstResource
0x214 RenderExternalResource * m_pLastResource
0x218 RenderExternalResource *[3] m_pReleaseList
0x224 RenderExternalResource * * m_ppReleaseListBack
0x228 IRenderSurface *[128] m_evictList
0x428 uint m_numEvictListElems
0x42c RenderPassData m_renderPasses
0x1748 CommonRenderModelInstance * m_pInstanceDataCommitList
0x174c CommonRenderTerrainInstance * m_pTerrainDataCommitList
0x1750 ulong64 m_mainThreadID
0x1758 ulong64 m_postCollectThreadID
0x1760 ulong64 m_flushThreadID
0x1768 IRenderEventCallback *[8] m_pEventCallbackList
```

### Data

struct, size 0xDC

```
0x0 short version
0x2 short family
0x4 short id
0x6 short type
0x8 int m_class
0xc short m_markerID
0xe short m_attachMarkerID
0x10 int m_attachType
0x14 float m_massOverride
0x18 float m_massOverrideWhenCarried
0x1c int m_portableHand
0x20 bool m_bUseJointMatrix
0x21 bool m_canBePickedUp
0x22 bool m_canBeDropped
0x23 bool m_preventJumping
0x24 bool m_ActivateSkipSyncFlag
0x28 ThrowData m_throwData
0x5c float[3] m_throwOffset
0x68 float m_throwMinSpeed
0x6c float m_throwMaxSpeed
0x70 int m_throwZBoost
0x74 int m_throwReference
0x78 float m_throwWindup
0x7c float m_throwTorque
0x80 float m_parabolaScale
0x84 float m_parabolaGravity
0x88 float m_parabolaT0
0x8c float m_parabolaT1
0x90 int m_parabolaSegments
0x94 uint m_parabolaCloseColor
0x98 uint m_parabolaColor
0x9c float m_parabolaAnimSpeed
0xa0 float m_parabolaThickness
0xa4 float m_parabolaLengthPerV
0xa8 float m_parabolaUWidth
0xac ObjectEffectFXA * m_parabolaEndFx
0xb0 bool m_ziplineCanBeHung
0xb4 float m_ziplineAngleOverride
0xb8 float m_ziplineRollingAmplitude
0xbc float m_ziplineRollingPeriod
0xc0 float m_hackDisableCollisionTime
0xc4 float m_dropSpeedDampen
0xc8 float m_dropMaxXYSpeed
0xcc float m_dropZBoost
0xd0 short m_name
0xd4 uint m_imageID
0xd8 short m_description
```

### Font

struct, size 0x4

```
0x0 FontInfo * mFontInfo
```

### GFxValue

struct, size 0x10

```
0x0 ObjectInterface * pObjectInterface
0x4 ValueType Type
0x8 ValueUnion Value
```

### GetLocalString

struct, size 0x20

```
0x1c int stringID
```

### Microphone

struct, size 0xD0

```
0x0 Position posPickup
0x30 Position posDirectional
0x60 Orientation orient
0xb0 Instance * pFollowInstance
0xb4 float narrowCos
0xb8 float wideCos
0xbc float minRange
0xc0 float distAmplify
0xc4 TimedRamp distAmplifyRamp
```

### MulticoreMode

enum

```
kMulticoreDisabled=0
kMulticoreFlush=1
kMulticoreFull=2
kMulticoreLegacy=3
```

### MultiplayerIndicatorNodeData

struct, size 0x18

```
0x0 MultiplayerIndicatorType type
0x4 Instance * targetInstance
0x8 ModelBoneOrMarkerReferenceWithContext * markerData
0xc float camUpOnScreenOffset
0x10 bool lineOfSight
0x11 uchar iconType
0x12 uchar consumableComponentType
0x14 Instance * ownerInstance
```

### NotificationDisplayManager

struct, size 0x34

```
0x24 NotificationDisplayManagerInputActionVeto m_InputActionVeto
0x28 bool m_VetoListenerAdded
0x2c IScaleformMovieInstance * m_pMenu
0x30 CursorMode m_PreviousCursorMode
```

### NxCallstackImpl

struct, size 0xC

```
0x4 bool s_Initialized
0x8 vector<nx::Callstack::Module,std::allocator<nx::Callstack::Module>_> * s_Modules
```

### NxExceptionsImpl

struct, size 0x24

```
0x4 bool m_bNoCrashDialog
0x5 bool s_ExceptionHandled
0x8 map<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>,std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>,std::less<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_>,nx::Allocator::NxStlAllocator<std::pair<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_const_,std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_>_>_> m_annotations
0x10 map<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>,std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>,std::less<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_>,nx::Allocator::NxStlAllocator<std::pair<std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_const_,std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_>_>_> m_customAnnotations
0x18 unique_ptr<crashpad::CrashpadClient,std::default_delete<crashpad::CrashpadClient>_> m_crashpadClient
0x1c unique_ptr<crashpad::CrashReportDatabase,std::default_delete<crashpad::CrashReportDatabase>_> m_crashpadDatabase
0x20 unique_ptr<crashpad::TSimpleStringDictionary<256,256,64>,std::default_delete<crashpad::TSimpleStringDictionary<256,256,64>_>_> m_crashpadAnnotations
```

### NxSteamImpl

struct, size 0x74

```
0x4 Callback<nx::NxSteamImpl,GameOverlayActivated_t,0> m_pOverlayActivated
0x18 Callback<nx::NxSteamImpl,PersonaStateChange_t,0> m_pPersonaStateChange
0x2c uint m_gameAppId
0x30 GameInterface * m_pGameInterface
0x34 Result m_eResult
0x38 bool m_bInitialized
0x39 bool m_bEnabled
0x3a bool m_bOverlayActive
0x3b bool m_bBigPictureModeActive
0x3c bool m_bDX12EnableSteamOverlay
0x40 map<CSteamID,std::function<void___cdecl(std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_const_&)>,std::less<CSteamID>,nx::Allocator::NxStlAllocator<std::pair<CSteamID_const_,std::function<void___cdecl(std::basic_string<char,std::char_traits<char>,nx::Allocator::NxStlAllocator<char>_>_const_&)>_>_>_> m_mUsernames
0x48 CSteamID m_localSteamID
0x50 _RTL_CRITICAL_SECTION m_lock
0x68 vector<nx::NxSteamImpl::CallbackStruct,std::allocator<nx::NxSteamImpl::CallbackStruct>_> m_callbacks
```

### PCDX11DeviceManager

struct, size 0xA230

```
0x14 PCDX11InternalResource * m_pFirstResource
0x18 PCDX11InternalResource * m_pLastResource
0x1c int m_refCount
0x20 DeviceStatus m_status
0x24 bool m_isSuspended
0x28 HWND__ * m_hFocusWindow
0x2c HINSTANCE__ * m_pD3DLib
0x30 HINSTANCE__ * m_pDXGILib
0x34 ID3D11Device * m_pD3DDevice
0x38 IDXGIFactory * m_pDXGIFactory
0x3c ID3D11DeviceContext * m_pImmediateContext
0x40 bool m_bIsRecreatingResources
0x41 bool m_isCreatingDevice
0x44 PCSettings m_settings
0xf4 PCSettings m_deferredSettings
0x1a4 bool m_isDeferredInit
0x1a5 bool m_hasStencil
0x1a8 ulong m_d3dBehaviorFlags
0x1ac PCDX11ShaderManager * m_pShaderManager
0x1b0 PCDX11StateManager * m_pStateManager
0x1b4 Array<cdc::PCDX11DeviceManager::AdapterInfo> m_adapters
0x1c0 AdapterInfo * m_pCurrentAdapter
0x1c4 int m_iNumMultiGPUs
0x1c8 PCDX11RenderContext * m_pMultiMonitorCheck
0x1cc IAmdDxExt * m_pAMDDxExt
0x1d0 IAmdDxExtQuadBufferStereo * m_pAMDStereo
0x1d4 void * m_nvStereoHandle
0x1d8 bool m_nvStereoEnabled
0x1d9 bool m_nvStereoLoaded
0x1da bool m_nvStereoActive
0x1db bool m_supportsNVDBT
0x1dc bool m_supportsRGBA16UNORMBlending
0x1dd bool m_bIsNVIDIA
0x1de bool m_bIsAMD
0x1e0 ulong m_threadId
0x1e4 void * m_renderThreadIdle
0x1e8 ResourceCreateQItem[1024] m_resourceCreateQ
0x21e8 ID3D11Resource *[8192] m_pDeleteResource
0xa1e8 void * m_resourceCreateThread
0xa1ec _RTL_CRITICAL_SECTION m_critSectCreateQueue
0xa204 long m_producerCreate
0xa208 long m_consumerCreate
0xa20c void * m_resourceQSemWrite
0xa210 void * m_resourceQSemRead
0xa214 long m_producerDelete
0xa218 long m_consumerDelete
0xa21c void * m_deleteQSemWrite
0xa220 void * m_deleteQSemRead
0xa224 bool m_bNVStereoParametersChanged
0xa225 bool m_bNVStereoEnabledChanged
0xa226 bool m_bNVQueuedStereoEnabled
0xa228 float m_fNVQueuedStereoDepth
0xa22c float m_fNVQueuedStereoStrength
```

### PCDX11RenderContext

struct, size 0x7C

```
0xc StereoMode m_stereoMode
0x10 bool m_isStereoScopicInterleaved
0x14 HWND__ * m_hwnd
0x18 uint m_RTwidth
0x1c uint m_RTheight
0x20 uchar m_refreshRate
0x21 bool m_inFullScreen
0x22 bool m_useMultiSample
0x23 bool m_tripleBuffer
0x24 bool m_highPrecisionRT
0x28 uint m_numBuffers
0x2c PCDX11DefaultRenderTarget * m_pBackBuffer
0x30 PCDX11DefaultRenderTarget * m_pPresentBuffer
0x34 PCDX11DepthBuffer * m_pDepthBuffer
0x38 PCDX11DefaultRenderTarget * m_pBackBufferSSAA
0x3c PCDX11DepthBuffer * m_pDepthBufferSSAA
0x40 IDXGISwapChain * m_pD3DSwapChain
0x44 ID3D11Texture2D * m_pD3DColorSurface
0x48 IDXGIOutput * m_pOutput
0x4c HashSet<cdc::PCDX11HeapRenderTarget_*> m_persistentRenderTargets
0x60 HashSet<cdc::PCDX11HeapDepthBuffer_*> m_persistentDepthBuffers
0x74 bool m_containsValidData
0x78 PCDX11RenderDevice * m_pRenderDevice
```

### PCDeviceManager

struct, size 0x344

```
0x14 PCInternalResource * m_pFirstResource
0x18 PCInternalResource * m_pLastResource
0x1c int m_refCount
0x20 DeviceStatus m_status
0x24 HWND__ * m_hFocusWindow
0x28 HINSTANCE__ * m_pD3DLib
0x2c IDirect3D9 * m_pD3D
0x30 IDirect3DDevice9 * m_pD3DDevice
0x34 bool m_bD3DDebugRuntime
0x38 _D3DCAPS9 m_d3dCaps
0x168 bool m_bIsRecreatingResources
0x169 bool m_isCreatingDevice
0x16a bool m_isPreserveD3DDevice
0x16c PCSettings m_settings
0x21c PCSettings m_deferredSettings
0x2cc bool m_isDeferredInit
0x2d0 _D3DPRESENT_PARAMETERS_ m_d3dPresentParams
0x308 bool m_hasStencil
0x30c _D3DDEVTYPE m_d3dDevType
0x310 ulong m_d3dBehaviorFlags
0x314 PCShaderManager * m_pShaderManager
0x318 PCStateManager * m_pStateManager
0x31c PCStaticPool * m_pStaticPool
0x320 Array<cdc::PCDeviceManager::AdapterInfo> m_adapters
0x32c AdapterInfo * m_pCurrentAdapter
0x330 PCRenderContext * m_pMultiMonitorCheck
0x334 ulong m_threadId
0x338 bool m_supportsNVDBT
0x339 bool m_bIsNVIDIA
0x33c JobChain * m_pRenderFlushJobChain
0x340 JobCategory * m_pRenderFlushJobCategory
```

### PCGameShell

struct, size 0x7E0

```
0x698 uint dontPauseOnFocusLoss
0x69c uint dontSleepOnFocusLoss
0x6a0 char[128] gamepad
0x720 PCSettings deviceSettings
0x7d0 int m_appTerminateDelay
0x7d4 uint m_quitTime
0x7d8 float m_aspectRatio
0x7dc float m_aspectRatioEyefinityIgnored
```

### RenderAPI

enum

```
kRenderAPIAuto=0
kRenderAPIDirect3D9=9
kRenderAPIDirect3D10=10
kRenderAPIDirect3D11=11
```

### RenderDevice

struct, size 0x18

```
0x4 LetterBox m_letterBox
```

### ScaleformManager

struct, size 0x18C

```
0x4 Array<cdc::RCPtr<ScaleformMovie>_> m_movieList
0x10 ScaleformRenderer * m_pRenderer
0x14 int[15] m_layersDisableReasons
0x50 bool m_bRenderingEnabled
0x54 GFxLoader * m_loader
0x58 GPtr<GFxFileOpener> m_pFileOpener
0x5c GPtr<GFxImageCreator> m_pImageCreator
0x60 GPtr<GFxTranslator> m_pTranslator
0x64 GPtr<GFxFontLib> m_pFontLib
0x68 GPtr<GFxRenderConfig> m_pRenderConfig
0x6c ScaleformMaterialTable * m_pMaterialTable
0x70 GPtr<GSoundRendererCDC> m_pSoundRenderer
0x74 language_t m_currentScaleformLanguage
0x78 ScaleformMovieInstance * m_mainViewportRootMovie
0x7c ScaleformSettings * m_pSettings
0x80 char[256] m_loadMovieName
0x180 ScaleformMovie * m_loadMovieDtp
0x184 Handle<ScaleformMovie> m_PersistentMovie
0x188 _func___cdecl_ScaleformMovie_ptr_char_ptr * m_pfnResolveCallback
```

### ScaleformMovie

struct, size 0x274

```
0x8 uint m_id
0xc ScaleformMovie m_dtp
0x180 char[128] m_movieName
0x200 ScaleformMovie * m_pOriginalDtp
0x204 GPtr<CustomImageLoader> m_pImageLoader
0x208 GPtr<GFxMovieDef> pMovieDef
0x20c GFxMovieInfo movieInfo
0x230 bool bVerbose
0x234 uint verboseFlags
0x238 bool bSuppressActionErrors
0x239 bool m_bDumped
0x23c Array<IScaleformMovieInstance_*> m_instances
0x248 Array<IScaleformMovieInstance_*> movieInstancesToClose
0x254 bool m_removeFlag
0x258 Array<ScaleformMovie::DynamicTexture> m_dynamicTextures
0x264 uint m_viewportX
0x268 uint m_viewportY
0x26c IRenderTarget * m_renderTarget
0x270 IDepthBuffer * m_depthBuffer
```

### ScaleformMovieInstance

struct, size 0x3D0

```
0x40 GPtr<ScaleformMovieExternalInterface> m_externalInterface
0x44 ScaleformRenderer * m_renderer
0x48 GPtr<GFxMovieView> m_gfxMovieInstance
0x4c Player * m_playerOwner
0x50 GFxValue m_directGfxValue
0x60 GFxValue[2] m_rightStickPos
0x80 float preLeftStickX
0x84 float preLeftStickY
0x88 float preLeftStickXForZone
0x8c float preLeftStickYForZone
0x90 GFxValue m_leftStickZone
0xa0 int preLeftStickZone
0xa4 GRect<float> m_visibleFrameRect
0xb4 float m_viewScaleX
0xb8 float m_viewScaleY
0xbc float m_viewOffsetX
0xc0 float m_viewOffsetY
0xc4 float m_mouseX
0xc8 float m_mouseY
0xcc int m_viewportUpdateCounter
0xd0 bool m_bHasApplyAspectScaleOffset
0xd1 bool m_bHasUpdateScreenInfo
0xd4 float m_stereoDepthFor2D
0xd8 IRenderTarget * m_renderTarget
0xdc IDepthBuffer * m_depthBuffer
0xe0 RenderViewport m_viewport
0x1e0 Vector3 m_scale
0x1f0 Vector3 m_bias
0x200 uint m_viewportX
0x204 uint m_viewportY
0x208 bool m_visible
0x20c uint m_renderFrame
0x210 bool m_isWorldSpace
0x211 bool m_isFacingCamera
0x212 bool m_isFacingOnAttach
0x213 bool m_bAttachToCamera
0x214 bool m_bAttachIn2D
0x215 bool m_bAttachToWorldPos
0x220 Vector3 m_worldScale
0x230 Matrix m_worldTransform
0x270 InstanceHandle m_worldSpaceInstanceHandle
0x278 ModelBoneOrMarkerReferenceWithContext * m_worldSpaceMarkerData
0x280 Matrix m_localSpaceOffset
0x2c0 Matrix m_worldSpaceOffset
0x300 Matrix m_facingSpaceOffset
0x340 Vector3 m_cameraFacingXAxis
0x350 Vector3 m_cameraFacingYAxis
0x360 Vector3 m_cameraFacingZAxis
0x370 bool m_bCameraFacingNeedsUpdate
0x371 bool m_bUseCameraScaling
0x374 float m_cameraScaleMin
0x378 float m_cameraScaleMax
0x37c float m_cameraScaleMinDistance
0x380 float m_cameraScaleMaxDistance
0x384 DampingFilter m_smoothedFocusPositionX
0x398 DampingFilter m_smoothedFocusPositionY
0x3ac DampingFilter m_smoothedFocusPositionZ
0x3c0 bool m_firstGoThrough
0x3c4 int m_RenderingEnabledCounter
0x3c8 _func___cdecl_void_ScaleformMovieInstance_ptr_void_ptr * m_preRenderCallback
0x3cc void * m_preRenderCallbackData
```

### Screen

struct, size 0xFE0

```
0x0 RenderViewport vp
0x100 SubFrameRect rect
0x110 float aspectRatioBias
0x114 float fovBias
0x118 float aperature
0x120 Vector3 ambientColor
0x130 Vector3 secondAmbientColor
0x140 Vector3[9] irradianceCoefficients
0x1d0 Vector3 rimColor
0x1e0 Vector4 rimDistances
0x1f0 Vector4 rimPowerVals
0x200 RenderFogParams fog
0x218 NonLinearHeightFogData nlhFog
0x438 float nlhDistFogUnusedWeight
0x43c float nlhHeightFogUnusedWeight
0x440 bool active
0x441 bool enableScreenShake
0x450 Camera camera
0x5e0 CameraComponent * cameraComponent
0x5e4 CameraShake * screenShake
0x5e8 ScreenRenderMgr * screenRenderMgr
0x5f0 Matrix lastProjectionMatrix
0x630 GraphicsOverrideSet graphicsOverrides
```

### ScreenID

enum

```
kScreen_FullScreen=0
kScreen_2x2_UpperLeft=1
kScreen_2x2_UpperRight=2
kScreen_2x2_LowerLeft=3
kScreen_2x2_LowerRight=4
kScreen_1x2_Left=5
kScreen_1x2_Right=6
kScreen_2x1_Top=7
kScreen_2x1_Bottom=8
kScreen_Total=9
kScreen_Invalid=10
kScreen_Current=4294967295
```

### States

enum

```
State_InUse=0
State_InCycle=1
State_Garbage=2
State_Root=3
State_Removed=4
```

### Subtitle

struct, size 0x24C

```
0x0 char[2][256] m_subtitleLine
0x200 float[2] m_subtitleLineDuration
0x208 uint m_subtitleQueueCount
0x20c char *[16] m_subtitleQueue
```

### TextChatDisplayManager

struct, size 0x708

```
0x4 IScaleformMovieInstance * m_pMenu
0x8 bool m_bChatWindowVisible
0x9 bool m_bChatTeamOnly
0xa char[128] m_textchatBuffer
0x8c TextChatDisplayManagerInputActionVeto m_InputActionVeto
0x90 CursorMode m_prevCursorMode
0x94 int m_lastcharReadOffset
0x98 int m_lastcharWriteOffset
0x9c int m_maxTextlinesVisible
0xa0 int m_chatReadOffset
0xa4 int m_chatWriteOffset
0xa8 ChatMessageData[12] m_chatMessages
```

### Transform

struct, size 0xC

```
0x0 float Position
0x4 float LeftVolume
0x8 float RightVolume
```

### UIMenuStatePCInvite

struct, size 0x14A0

```
0x1470 float m_cleanUpFailedSendMsgTimer
0x1474 vector<int,std::allocator<int>_> m_inviteSentToFriendIndex
0x1480 float m_cleanUpCopyCodeTimer
0x1484 List<int> m_callbackHandles
0x1488 vector<UIMenuStatePCInvite::FriendData,std::allocator<UIMenuStatePCInvite::FriendData>_> m_friendData
0x1494 int m_currentListSelectionButtonID
```

### UIMenuType

enum

```
UIMenuType_StartMenu=0
UIMenuType_InitialScreen=1
UIMenuType_MainMenu=2
UIMenuType_MainMenuV2=3
UIMenuType_ExtrasMenu=4
UIMenuType_LoadGame=5
UIMenuType_SaveGame=6
UIMenuType_Loading=7
UIMenuType_Pause=8
UIMenuType_YesNoDialog=9
UIMenuType_OkDialog=10
UIMenuType_JoiningSession=11
UIMenuType_RadialSelect=12
UIMenuType_WeaponStatus=13
UIMenuType_PlayerHealth=14
UIMenuType_GrappleIndicator=15
UIMenuType_ActionPrompt=16
UIMenuType_FloatingPrompt=17
UIMenuType_StatusMenu=18
UIMenuType_StatusMenuFullScreen=19
UIMenuType_WeaponConfirmPrompt=20
UIMenuType_CampsiteMicroSkill=21
UIMenuType_CampsiteMicroTravel=22
UIMenuType_CampsiteMicroCrafting=23
UIMenuType_24=24
UIMenuType_CampsiteMicroProgress=24
UIMenuType_CampsiteMenuFullScreen=25
UIMenuType_27=27
UIMenuType_CampsiteMicro=28
UIMenuType_CampsiteNavigation=29
UIMenuType_UIPlusActionPrompt=30
UIMenuType_UIPlusPassiveMessagePrompt=31
UIMenuType_UIPlusActiveMessagePrompt=32
UIMenuType_UIPlusDangerPrompt=33
UIMenuType_InventorySelector=34
UIMenuType_GameHUD=35
UIMenuType_Reticle=36
UIMenuType_AmmoCount=37
UIMenuType_Reload=38
UIMenuType_AdrenalineMeter=39
UIMenuType_SaveIcon=40
UIMenuType_Calibration=41
UIMenuType_Leaderboards=42
UIMenuType_Options_MKB=43
UIMenuType_Controls_PC=44
UIMenuType_MultiplayerMenu=45
UIMenuType_MultiplayerMenuV2=46
UIMenuType_MultiplayerMenuV3=47
UIMenuType_MainMenu_Multiplayer=48
UIMenuType_Multiplayer_WeaponSelect=49
UIMenuType_Multiplayer_IndicatorArrows=50
UIMenuType_Multiplayer_Lobby=51
UIMenuType_CampsiteSkill=52
UIMenuType_CampsiteFastTravel=53
UIMenuType_CampsiteCrafting=54
UIMenuType_CampsiteCraftingWeaponMarker=55
UIMenuType_Multiplayer_ResultsScreen=56
UIMenuType_Multiplayer_PingTool=57
UIMenuType_ExtrasMenuV2=58
UIMenuType_ExtrasArtGallery=59
UIMenuType_CharacterProfile=60
UIMenuType_MainMenu3D=61
UIMenuType_MultiplayerMenu3D=62
UIMenuType_ExtrasMenu3D=63
UIMenuType_OptionsMenu=64
UIMenuType_OptionsMenu3D=65
UIMenuType_LegalScreen=66
UIMenuType_PressStartScreen=67
UIMenuType_MultiplayerMenu_SubLevels=68
UIMenuType_MultiplayerMenu_SubLevels3D=69
UIMenuType_Credits=70
UIMenuType_DLC_Store=71
UIMenuType_Multiplayer_InstinctMessage=72
UIMenuType_Multiplayer_WeaponLoadouts=73
UIMenuType_Multiplayer_InGame_WeaponLoadouts=74
UIMenuType_Multiplayer_StatusMenu=75
UIMenuType_StatusMenu_Map=76
UIMenuType_StatusMenu_Skills=77
UIMenuType_StatusMenu_Salvage=78
UIMenuType_StatusMenu_Relics=79
UIMenuType_StatusMenu_Diaries=80
UIMenuType_StatusMenu_Tombs=81
UIMenuType_SkipMovie=82
UIMenuType_Collectible_SetUpdate=83
UIMenuType_ObjectiveIndicatorHUD=84
UIMenuType_Region_Complete_Notification=85
UIMenuType_TutorialMenu=86
UIMenuType_Multiplayer_Accolades=87
UIMenuType_Multiplayer_PlayerProfile=88
UIMenuType_Multiplayer_HUD=89
UIMenuType_Subtitle=90
UIMenuType_SquareEnix=91
UIMenuType_SquareEnixMembers=92
UIMenuType_Multiplayer_RoundHighlights=93
UIMenuType_WaitForStreaming=94
UIMenuType_HUDAdjustment=95
UIMenuType_TutorialSkills=96
UIMenuType_SquareEnixVideos=97
UIMenuType_InGameSaveSlot=98
UIMenuType_GraphicsMenu=99
UIMenuType_TextChat=100
UIMenuType_Eula=101
UIMenuType_PC_Invite=102
UIMenuType_PC_InviteRequests=103
UIMenuType_PC_JoinWithCode=104
UIMenuType_PC_InviteNotifications=105
UIMenuType_None=4294967295
```

### UiMenuStateBase

struct, size 0x1460

```
0x10 Callback2P<UiMenuStateBase,void,dtp::SessionEvent,void_*> * m_pSessionCallback
0x14 uint m_SessionEvents
0x18 short m_StateID
0x1a bool m_bExcludeFromStack
0x1b bool m_bForcePause
0x1c bool m_bInputRequired
0x1d bool m_bInputAllowed
0x1e bool m_bQueueScaleformMovieClear
0x1f bool m_b3dScaleformMovie
0x20 bool m_bAllowTimeBeforeClosing
0x21 bool m_bShouldClearSelectionOnBack
0x22 bool m_bShouldClosePreviousState
0x24 int m_CurrentSelectionIndex
0x28 int m_PreferredSelectionIndex
0x2c int m_MaxSelectionIndex
0x30 IScaleformMovieInstance * m_pScaleformMovieInstance
0x34 IScaleformMovieInstance * m_pScaleformMovieInstanceToBeClosed
0x38 GFxValue m_root_mc
0x48 GFxValue m_stateContainer_mc
0x58 float m_CloseMovieTimer
0x5c ScaleformMovie * m_pScaleformMovie
0x60 UIMenuType m_MenuType
0x64 char * m_pMovieStateName
0x70 NavigationItem[105] m_NavItems
0x1420 NavigationState m_NavState
0x1424 bool m_bNavItemsRegistered
0x1425 bool m_bNavAllowEdgeWrapping
0x1430 Vector2 m_EdgeDelta
0x1440 Instance * m_pTitleInstance
0x1444 bool m_isTitleVisible
0x1448 Callback2P<UiMenuStateBase,void,Instance_*,int> m_TitleCallback
0x1454 TITLES_3D m_TitleType
0x1458 UnregisteredNavItemNavigation m_unregisteredNavItemNavigation
```

### UiMenuStateBasicMatchSetup

struct, size 0x1480

```
0x1470 schar m_MatchType
0x1471 schar m_MatchMode
0x1474 SessionSearchParams * m_pSessionSearchParams
0x1478 bool m_bUseLastSelectedFromSave
```

### UiMenuStateGeneric

struct, size 0x1470

```
0x1460 bool m_bMouseCallbackSet
```

### UiMenuStateLobby

struct, size 0x14F0

```
0x1474 NetGameTimer * m_pCountdownTimer
0x1478 NetGameTimer * m_pMapVoteCountdownTimer
0x147c ImageLoaderManager * m_pImageLoaderManager
0x1480 Callback2P<UiMenuStateLobby,void,int,int> m_LeaveSessionQueryResultCB
0x1490 int m_LeaveSessionMsgId
0x1494 NavArea m_NavArea
0x1498 int m_MapAndMenuSelectionIndex
0x149c int m_ProfileSelectionIndex
0x14a0 LobbyState m_State
0x14a4 int m_LoadedStreamLayerID
0x14a8 int m_CurrentStreamLayerIndex
0x14ac FrontEndObjectLoader m_LobbyObjectLoader
0x14c0 Callback2P<UiMenuStateLobby,void,Instance_*,int> m_SelectedCharacterCallback
0x14d0 List<UiMenuStateLobby::LobbyCharacterInfo> m_SelectedCharacterObjectIDs
0x14d4 List<UiMenuStateLobby::LobbyCharacterInfo> m_CharacterObjectIDsToBeDeleted
0x14d8 bool m_HasLocalPlayerVoted
0x14dc GameTimer m_HintTimer
0x14e8 uint m_CurrentHintIndex
0x14ec bool m_MatchOptionsChanged
```

### UiMenuStateManager

struct, size 0x1838

```
0x8 UiMenuStateBase *[89] m_States
0x16c short[32] m_NavigationStack
0x1ac short m_StateCurr
0x1ae short m_StateNext
0x1b0 short m_StatePrev
0x1b4 Array<int> m_InputActionList
0x1c0 ulong64 m_HeldInputBlockTimer
0x1c8 ulong64 m_AllInputBlockTimer
0x1d0 float m_StateTransitionTimer
0x1d4 float m_NoViewCullTimer
0x1d8 uint m_ProcessGuard
0x1dc FrontEndObjectLoader m_ObjectLoader
0x1f0 Instance * m_pTitleInstance
0x1f4 char[89][64] m_StateNames
```

### UiMenuStateMatchOptions

struct, size 0x1480

```
0x1470 Array<UiMenuStateMatchOptions::OptionItem> m_optionItems
```

### UiMenuStateMultiplayerMenu

struct, size 0x18C0

```
0x1478 Callback2P<UiMenuStateMultiplayerMenu,void,cdc::cdcOL::RequestResult,cdc::OLRequest_*> mNetSessionCallback
0x1488 RCPtr<cdc::OLInfocastRequest> m_infocastRq
0x148c char[1024] m_pInfocastMsg
0x1890 Callback2P<UiMenuStateMultiplayerMenu,void,int,int> m_NoOnlinePriviligesCB
0x18a0 FrontEndObjectLoader m_ObjectLoader
0x18b4 bool m_bPreventCharacterUnload
```

### UiMenuStateScoreMenuBase

struct, size 0x14A0

```
0x1474 Array<UiMenuStateScoreMenuBase::ScorePanelTeamInfo_*> m_teamsInfo
0x1480 Array<UiMenuStateScoreMenuBase::ScorePanelPlayerInfo> m_playersInfo
0x148c Handle<cdc::SoundOwner> m_resultScreenLoopSound
0x1490 GameWinningResult m_localPlayerResult
0x1494 uint m_localPlayerTeamId
```
