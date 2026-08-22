# Weird

`Weird` is an experimental adventure game engine.

The goal of this game engine is to run `Return to Monkey Island`.
Today you can't do anything with it, it's still too early.

## Build

First build libraries

```sh
./build_ig.sh
./build_spine.sh
```

Then build executable

`./build.sh`

## Dependencies

* dearimgui
* FMOD (https://www.fmod.com/), legal information: https://www.fmod.com/legal
* fontstash
* https://github.com/mattiasgustavsson/libs
* pico-match
* sokol
* spine-c runtime
* stb: stb_image & stb_truetype https://github.com/nothings/stb

## TODO

* [ ] fix arena usage
* [ ] fix mem usage
* [ ] compile with C99
* [ ] fix warnings
* [ ] sprite animation
* [ ] spine animation
* [ ] clean code
* [ ] actors
* [ ] walkboxes
* [ ] emitters
* [ ] yack
* [ ] savegames
* [ ] sound
* [ ] shaders
* [ ] achievements
* [ ] inputs
* [ ] be more consistent in naming types, functions
* [x] max width in text
* [x] parse colors in text
* [ ] font with outlining (only used with "Game Paused")
* [x] add imgui
* [x] draw rectangle with corner radius

## Functions implementation progress

### [x] CoreLib

* [x] setdelegate
* [x] roottable
* [x] print
* [x] sizeof
* [x] array
* [x] error
* [x] dumpvar
* [x] dumpstack
* [x] point
* [x] pointx
* [x] pointy
~~* [ ] clone~~
~~* [ ] getdelegate~~
~~* [ ] safeget~~
~~* [ ] suspendthread~~
~~* [ ] sysexit~~
~~* [ ] dumpupvars~~
~~* [ ] dumptable~~
~~* [ ] tracef~~
~~* [ ] halt~~

### [ ] VMlib

* [ ] trace
* [ ] threadpause
* [ ] threadpauselocal
* [ ] threadpauseable
* [ ] addconsolebutton
* [ ] breakwhilesound
* [ ] breakwhileinputoff
* [ ] breakwhileyacking
* [ ] gameprop
* [ ] _restartgame
* [x] startthread
* [x] startglobalthread
* [x] stopthread
* [x] threadid
* [x] threadpauseglobal
* [x] threadrunning
* [x] breakhere
* [x] breaktime
* [x] printlog
* [x] breakwhilerunning
* [x] breakwhiletalking
* [x] breakwhileyacking
* [x] breakwhilewalking
* [x] breakwhilecutscene
* [x] breakwhileanimating
* [x] breakwhilecamera
* [x] breakuntilevent
* [x] quitgame
~~* [ ] loglevel~~
~~* [ ] watchvar~~
~~* [ ] compilestring~~
~~* [ ] triggerevent~~
~~* [ ] getuserdata~~

### [] Stdlib

* [ ] hash
* [ ] randomodds
* [ ] angle
* [ ] motor
* [ ] chr
* [ ] strfindi
* [ ] arrayadd
* [ ] arrayinsertbefore
* [ ] arrayinsertafter
* [ ] arraylast
* [ ] arrayfilter
* [ ] arrayrsort
* [ ] appendfile
* [x] random
* [x] randomseed
* [x] randomfrom
* [x] distance
* [x] normalize
* [x] min
* [x] max
* [x] lerp
* [x] clamp
* [x] sin
* [x] cos
* [x] abs
* [x] pow
* [x] as_int
* [x] as_float
* [x] as_string
* [x] regexcompile
* [x] regexcapture
* [x] strreplace
* [x] strfind
* [x] strsplit
* [x] strlast
* [x] strhash
* [x] strslice
* [x] format
* [x] strupper
* [x] strtime
* [x] strstartswith
* [x] strendswith
* [x] strfill
* [x] strtrim
* [x] arrayappend
* [x] arrayprepend
* [x] arrayresize
* [x] arrayfind
* [x] arrayremoveindex
* [x] arrayfindremove
* [x] arrayshuffle
* [x] arrayremovefirst
* [x] arrayremovelast
* [x] arraycount
* [x] arraysort
* [x] is_table
* [x] is_array
* [x] is_int
* [x] is_float
* [x] is_string
* [x] is_number
* [x] is_function
* [x] is_point
* [x] gametime
* [x] frametime
* [x] systemtime
* [x] hasuserpref
* [x] setuserpref
* [x] getuserpref
* [x] setprivatepref
* [x] getprivatepref
* [x] syncprefs
* [x] loadtsv
* [x] loadtsvarray
* [x] loadarray
~~* [ ] ord~~
~~* [ ] as_point~~
~~* [ ] regexmatch~~
~~* [ ] regexcaptureall~~
~~* [ ] strlines~~
~~* [ ] strseperate~~
~~* [ ] strjoin~~
~~* [ ] strfirst~~
~~* [ ] strcount~~
~~* [ ] strlen~~
~~* [ ] strlower~~
~~* [ ] strfromunicode~~
~~* [ ] strguid~~
~~* [ ] arrayfirst~~
~~* [ ] microtime~~
~~* [ ] addprivatepref~~
~~* [ ] plot~~
~~* [ ] assetexists~~
~~* [ ] loadtsvtable~~
~~* [ ] arrayapply~~
~~* [ ] arrayextend~~


### [ ] GameLib

* [ ] reloadLanguage
* [ ] iskeydown
* [ ] joystickPosition
* [ ] joystickVibrate
* [ ] send_key
* [ ] overlayFlashColor
* [ ] overlayLightning
* [ ] overlayColor
* [ ] overlayColorTo
* [ ] screenFadeout
* [ ] fontProps (spacing, baseLine, lineSpacing, indent)
* [ ] fontProp
* [ ] roomForID
* [ ] refreshUI
* [ ] startYack
* [ ] endYack
* [ ] pauseYack
* [ ] yackChoice
* [ ] inYack
* [ ] yackDoOverride
* [ ] freezeGame
* [ ] pauseGame
* [ ] gameFullscreen
* [ ] keyToString
* [ ] quickMessage
* [ ] cameraShake
* [ ] saveGame
* [ ] loadGame
* [ ] copyGame
* [ ] emitterProp
* [ ] lightingFilter
* [ ] distortionFilter
* [ ] spyglassFilter
* [ ] stanOverlayImage
* [ ] walkboxSettings
* [ ] markAchievement
* [ ] defineAchievement
* [ ] achievementProgress
* [ ] isPreloading
* [x] isSavegame
* [x] translate
* [x] setLanguage
* [x] setLanguageVO
* [x] getLanguage
* [x] getLanguageVO
* [x] roomFadeout
* [x] roomFadein
* [x] createFont
* [x] fontAddImage
* [x] inputState
* [x] cutscene
* [x] inCutscene
* [x] cutsceneDoOverride
* [x] stringToKey
~~* [ ] screenFadein~~
~~* [ ] objectForID~~
~~* [ ] actorForID~~
~~* [ ] flipDir~~
~~* [ ] endCutScene~~
~~* [ ] interp~~
~~* [ ] fastClear~~
~~* [ ] emulateScreen~~
~~* [ ] shaderProps~~
~~* [ ] analyticsEvent~~
~~* [ ] adhocEvent~~
~~* [ ] debugError~~
~~* [ ] debugFatal~~
~~* [ ] debugCrash~~

### [ ] RoomLib

* [ ] cameraRotateFromTo
* [ ] cameraRotate
* [ ] cameraOffset
* [ ] cameraOffsetFromTo
* [ ] cameraMoveTo
* [ ] isCameraMoving
* [ ] cameraShipMotion
* [ ] cameraStopShipMotion
* [ ] cameraBounds
* [ ] findObjectsAround
* [ ] findActorObjectAt
* [ ] findAllActors
* [ ] roomSize
* [ ] roomLayer
* [ ] walkboxHidden
* [ ] ambientLight
* [ ] roomLightPosition
* [ ] roomLightEnable
* [ ] clampInWalkbox
* [ ] cameraMagnetEnabled
* [ ] preloadRoom
* [ ] preloadSheet
* [ ] roomWindAngle
* [ ] roomWindSpeed
* [x] enableTrigger
* [x] addTrigger
* [x] removeTrigger
* [x] defineRoom
* [x] enterRoom
* [x] roomToScreen
* [x] screenToRoom
* [x] cameraFollow
* [x] cameraAt
* [x] cameraZoomFromTo
* [x] cameraZoom
* [x] findAllObjects
* [x] findRoom
* [x] roomprop
~~* [ ] findObjectAt~~
~~* [ ] findActorAt~~

### [ ] ImageLib

* [ ] imageName
* [ ] imageTextOutline
* [ ] imageAlign
* [ ] imageOffsetNoise
* [ ] findButtonAt
* [ ] buttonAdjust
* [x] createImage
* [x] createTextImage
* [x] createRectImage
* [x] createLineImage
* [x] imageReplaceText
* [x] deleteImage
* [x] imageScale
* [x] imageScaleFromTo
* [x] imageRotate
* [x] imageSize
* [x] imageAt
* [x] imageMoveFromTo
* [x] imageAlpha
* [x] imageAlphaFromTo
* [x] imageColor
* [x] imageWiggle
* [x] imageSort
* [x] imageHide
* [x] imageTouchable
* [x] imageClampToScreen
* [x] imageParentChild
* [x] imagePushPopFrozen
* [x] isImageValid
* [x] createButton
~~* [ ] detachImage~~
~~* [ ] deleteImagesChildren~~
~~* [ ] imageQuickPop~~
~~* [ ] imageTextDropShadow~~
~~* [ ] imageTextStrikethrough~~
~~* [ ] imageFilter~~
~~* [ ] imageScissor~~
~~* [ ] imagePushPopHidden~~
~~* [ ] isImageHidden~~

### [ ] EntityLib

* [ ] objectState
* [ ] playRandomLoop
* [ ] preloadActor
* [ ] preloadSpine
* [ ] preloadEmitter
* [ ] actorSpineAttachment
* [ ] actorHideLayer
* [ ] actorShowLayer
* [ ] actorMoveFromTo
* [ ] objectMoveFromTo
* [ ] actorWalkForward
* [ ] actorDistanceTo
* [ ] actorScaledWalkSpeed
* [ ] actorUseWalkboxSet
* [ ] objectHotspot
* [ ] actorHotspot
* [ ] objectUseDir
* [ ] objectUseDir2
* [ ] objectCenterPos
* [ ] actorUsePos2
* [ ] objectUsePos2
* [ ] objectUseLighting
* [ ] actorUseLighting
* [ ] objectPosition
* [ ] actorPosition
* [ ] actorPos
* [ ] actorZSort
* [ ] objectZSort
* [ ] isActor
* [ ] isActorWalking
* [ ] isActorInTrigger
* [ ] actorRenderOffset
* [ ] actorSkew
* [ ] objectOffset
* [ ] objectOffsetTo
* [ ] objectOffsetFromTo
* [ ] actorOffset
* [ ] actorOffsetTo
* [ ] objectAttachToLayer
* [ ] actorColor
* [ ] createObject
* [ ] actorMouthFrames
* [ ] objectAttachEmitter
* [ ] objectDetachEmitter
* [ ] objectStartEmitter
* [ ] objectStopEmitter
* [ ] objectKillEmitter
* [ ] entityAttachSprite
* [ ] entityDetachSprite
* [ ] objectEmitter
* [ ] actorSetScreenSpace
* [ ] actorAnimationTimeScale
* [ ] actorAnimationInterlaced
* [x] playAnimation
* [x] actorAnimationPlaying
* [x] actorHasAnimation
* [x] sayLine
* [x] actorStopTalking
* [x] actorAt
* [x] objectAt
* [x] actorRoom
* [x] createActor
* [x] createSpineActor
* [x] actorSpineCostume
* [x] actorSpineSkin
* [x] actorWalkTo
* [x] actorFastWalk
* [x] actorStopWalking
* [x] actorStand
* [x] actorFace
* [x] actorFacing
* [x] actorLockFacing
* [x] actorTurnTo
* [x] setSelectedActor
* [x] actorWalkSpeed
* [x] objectHidden
* [x] objectTouchable
* [x] actorHidden
* [x] actorTouchable
* [x] objectTargetPos
* [x] actorUsePos
* [x] objectUsePos
* [x] isActorTalking
* [x] isActorInRoom
* [x] actorMasterScale
* [x] objectScale
* [x] objectScaleFromTo
* [x] objectRotate
* [x] objectRotateTo
* [x] objectRotateFromTo
* [x] objectAlpha
* [x] objectAlphaTo
* [x] objectAlphaFromTo
* [x] actorScale
* [x] actorScaleFromTo
* [x] actorRotate
* [x] actorRotateTo
* [x] actorRemapAnimation
* [x] objectColor
* [x] actorCameraOffset
* [x] createTextObject
* [x] deleteObject
* [x] actorProp
* [x] objectProp
* [x] actorAttachImage
* [x] actorDetachImage
* [x] actorBlendAnimation
~~* [ ] isSpineAnimationPlaying~~
~~* [ ] actorOffsetFromTo~~
~~* [ ] objectScaleTo~~
~~* [ ] isAnimationPlaying~~
~~* [ ] actorRoomScale~~
~~* [ ] actorCostume~~
~~* [ ] actorScaleTo~~
~~* [ ] actorRotateFromTo~~
~~* [ ] actorAlpha~~
~~* [ ] actorAlphaTo~~
~~* [ ] actortAlphaFromTo~~
~~* [ ] objectSetText~~
~~* [ ] objectAnimationLength~~
~~* [ ] entityRenderGroup~~
~~* [ ] actorAnimationLength~~
~~* [ ] objectAnimationTimeScale~~
~~* [ ] objectAnimationInterlaced~~
~~* [ ] objectWindFactor~~

### [ ] SoundLib

* [ ] soundListenerAt
* [ ] flushLoadingSounds
* [x] defineSound
* [x] soundVolume
* [x] soundMute
* [x] playTalkie
* [x] playTalkieAt
* [x] playSound
* [x] playSoundAt
* [x] stopSound
* [x] stopLocalSounds
* [x] stopAllSounds
* [x] pauseAllSounds
* [x] soundParam
* [x] isSoundPlaying
* [x] flushSounds
~~* [ ] validateSound~~
~~* [ ] loadSoundBank~~
~~* [ ] playSoundVolume~~

### Callbacks

* [ ] _receiveKeyDown
* [ ] _receiveKeyUp
* [ ] _receiveRefreshPrefs
* [ ] _receiveClickedUpOffButton
* [ ] _receiveClickedBlocked
* [ ] _receiveClickedDragAt
* [ ] _receiveTouchCanceled
* [ ] _receiveMouseMoved
* [ ] _receivePauseAllSounds
* [ ] _receiveStartYack
* [ ] _receiveEndYack
* [ ] _receiveBeginYackChoices
* [ ] _receiveAddYackChoice
* [ ] _receiveShowYackChoices
* [ ] _receiveEndYackChoices
* [ ] _receiveYackSayLine
* [ ] _receiveYackChoice
* [ ] _triggerEvent
* [ ] _receivePauseGame
* [ ] _receiveCanPauseGame
* [ ] _quitGame
* [ ] _receiveMouseWheel
* [ ] _receiveAnimatonViewer
* [ ] receivePreSaveGame
* [ ] receivePostLoadGame
* [ ] _receivePreSaveGame
* [ ] _receivePostLoadGame
* [ ] _receiveLoadCheck
* [ ] _receiveSaveCheck
* [ ] _receiveLoadUI
* [ ] _receiveSaveUI
* [ ] _receiveSaveUI2
* [ ] _receiveControllerPos
* [ ] _receiveChangeLanguage
* [ ] _receiveSwipe
* [x] _receiveStartedAnimation
* [x] _triggerCallback
* [x] receivePreLoadGame
* [x] _receivePreLoadGame
* [x] receiveCreatedSpine
* [x] receiveAppLayoutDidChange
* [x] _sayingLine
* [x] _receiveActorArrived
* [x] _receiveEnterRoom
* [x] _receiveExitRoom
* [x] _receiveEnterActor
* [x] _receiveExitActor
* [x] _receiveEnterObject
* [x] _receiveExitObject
* [x] _receiveClickedDownAt
* [x] _hoverObject
* [x] _receiveClickedUpAt
* [x] _receiveCameraMoved
* [x] _startSayline
* [x] _doneSayline
* [x] _receiveActorWalkTo
* [x] _receiveActorWalkToAbort
* [x] _selectedActorChanged
* [x] receiveStateChange
* [x] _startCutscene
* [x] _endCutscene
* [x] _overrideCutscene
* [x] _receiveGameFocus
~~* [ ] _receiveDebugSetting~~
~~_receiveKeyPress~~
~~_receiveScancodePress~~
~~_receiveIsOnStartScreen~~

## Misc

* opcode FCALL/CALL with a native function is patched to OP_CALL_NATIVE or OP_FCALL_NATIVE with the native function index and params count encoded in the opcode, so that next time this call is executed it will directly call the native function without needing to go through this resolution process again
* thread states:
  - 0xca: suspended
  - 0xcb: running
  - 0xcc: return has been hit
  - 0xcd: call in progress
  - 0xce: hit breakpoint