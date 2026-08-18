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
* [x] startthread
* [x] startglobalthread
* [x] stopthread
* [x] threadid
* [ ] threadpause
* [x] threadpauseglobal
* [ ] threadpauselocal
* [ ] threadpauseable
* [x] threadrunning
* [x] breakhere
* [x] breaktime
* [x] printlog
* [ ] addconsolebutton
* [x] breakwhilerunning
* [ ] breakwhilesound
* [x] breakwhiletalking
* [x] breakwhileyacking
* [ ] breakwhilewalking
* [ ] breakwhileinputoff
* [ ] breakwhileyacking
* [x] breakwhilecutscene
* [x] breakwhileanimating
* [ ] breakwhilecamera
* [x] breakuntilevent
* [ ] gameprop
* [x] quitgame
* [ ] _restartgame
~~* [ ] loglevel~~
~~* [ ] watchvar~~
~~* [ ] compilestring~~
~~* [ ] triggerevent~~
~~* [ ] getuserdata~~

### [] Stdlib

* [ ] hash
* [x] random
* [ ] randomodds
* [x] randomseed
* [x] randomfrom
* [x] distance
* [x] normalize
* [ ] angle
* [x] min
* [x] max
* [x] lerp
* [ ] motor
* [x] clamp
* [x] sin
* [x] cos
* [x] abs
* [x] pow
* [ ] chr
* [x] as_int
* [x] as_float
* [x] as_string
* [x] regexcompile
* [x] regexcapture
* [x] strreplace
* [x] strfind
* [ ] strfindi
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
* [ ] arrayadd
* [x] arrayresize
* [x] arrayfind
* [x] arrayremoveindex
* [x] arrayfindremove
* [ ] arrayinsertbefore
* [ ] arrayinsertafter
* [x] arrayshuffle
* [ ] arraylast
* [x] arrayremovefirst
* [x] arrayremovelast
* [ ] arrayfilter
* [x] arraycount
* [x] arraysort
* [ ] arrayrsort
* [x] is_table
* [x] is_array
* [x] is_int
* [x] is_float
* [x] is_string
* [x] is_number
* [x] is_function
* [x] is_point
* [ ] appendfile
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

* [x] translate
* [x] setLanguage
* [x] setLanguageVO
* [x] getLanguage
* [x] getLanguageVO
* [ ] reloadLanguage
* [ ] iskeydown
* [ ] joystickPosition
* [ ] joystickVibrate
* [ ] send_key
* [ ] overlayFlashColor
* [ ] overlayLightning
* [ ] overlayColor
* [ ] overlayColorTo
* [x] roomFadeout
* [ ] screenFadeout
* [x] roomFadein
* [x] createFont
* [x] fontAddImage
* [ ] fontProps (spacing, baseLine, lineSpacing, indent)
* [ ] fontProp
* [ ] roomForID
* [ ] refreshUI
* [x] inputState
* [ ] startYack
* [ ] endYack
* [ ] pauseYack
* [ ] yackChoice
* [x] cutscene
* [x] inCutscene
* [ ] inYack
* [x] cutsceneDoOverride
* [ ] yackDoOverride
* [ ] freezeGame
* [ ] pauseGame
* [ ] gameFullscreen
* [x] stringToKey
* [ ] keyToString
* [ ] quickMessage
* [ ] cameraShake
* [ ] saveGame
* [ ] loadGame
* [ ] copyGame
* [ ] isSavegame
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

* [x] defineRoom
* [x] enterRoom
* [x] roomToScreen
* [x] screenToRoom
* [x] cameraFollow
* [x] cameraAt
* [x] cameraZoomFromTo
* [x] cameraZoom
* [ ] cameraRotateFromTo
* [ ] cameraRotate
* [ ] cameraOffset
* [ ] cameraOffsetFromTo
* [ ] cameraMoveTo
* [ ] isCameraMoving
* [ ] cameraShipMotion
* [ ] cameraStopShipMotion
* [ ] cameraBounds
* [ ] addTrigger
* [ ] removeTrigger
* [ ] enableTrigger
* [ ] findObjectsAround
* [ ] findActorObjectAt
* [x] findAllObjects
* [ ] findAllActors
* [ ] roomSize
* [x] findRoom
* [ ] roomLayer
* [ ] walkboxHidden
* [ ] ambientLight
* [ ] roomLightPosition
* [ ] roomLightEnable
* [ ] clampInWalkbox
* [ ] cameraMagnetEnabled
* [x] roomprop
* [ ] preloadRoom
* [ ] preloadSheet
* [ ] roomWindAngle
* [ ] roomWindSpeed
~~* [ ] findObjectAt~~
~~* [ ] findActorAt~~

### [ ] ImageLib

* [x] createImage
* [x] createTextImage
* [x] createRectImage
* [x] createLineImage
* [ ] imageName
* [x] imageReplaceText
* [x] deleteImage
* [x] imageScale
* [x] imageScaleFromTo
* [ ] imageTextOutline
* [x] imageRotate
* [x] imageSize
* [x] imageAt
* [x] imageMoveFromTo
* [ ] imageAlign
* [x] imageAlpha
* [x] imageAlphaFromTo
* [x] imageColor
* [x] imageWiggle
* [ ] imageOffsetNoise
* [x] imageSort
* [x] imageHide
* [x] imageTouchable
* [x] imageClampToScreen
* [x] imageParentChild
* [x] imagePushPopFrozen
* [x] isImageValid
* [ ] findButtonAt
* [x] createButton
* [ ] buttonAdjust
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
* [x] playAnimation
~~* [ ] isAnimationPlaying~~
* [x] actorAnimationPlaying
* [ ] playRandomLoop
* [x] actorHasAnimation
* [x] sayLine
* [x] actorStopTalking
* [x] actorAt
* [x] objectAt
* [x] actorRoom
~~* [ ] actorRoomScale~~
* [x] createActor
* [x] createSpineActor
~~* [ ] actorCostume~~
* [x] actorSpineCostume
* [x] actorSpineSkin
* [ ] preloadActor
* [ ] preloadSpine
* [ ] preloadEmitter
* [ ] actorSpineAttachment
* [ ] actorHideLayer
* [ ] actorShowLayer
* [x] actorWalkTo
* [ ] actorMoveFromTo
* [ ] objectMoveFromTo
* [ ] actorWalkForward
* [x] actorFastWalk
* [x] actorStopWalking
* [x] actorStand
* [x] actorFace
* [x] actorFacing
* [x] actorLockFacing
* [x] actorTurnTo
* [x] setSelectedActor
* [ ] actorDistanceTo
* [x] actorWalkSpeed
* [ ] actorScaledWalkSpeed
* [x] objectHidden
* [x] objectTouchable
* [x] actorHidden
* [x] actorTouchable
* [ ] actorUseWalkboxSet
* [ ] objectHotspot
* [ ] actorHotspot
* [ ] objectUseDir
* [ ] objectUseDir2
* [ ] objectCenterPos
* [x] objectTargetPos
* [x] actorUsePos
* [x] objectUsePos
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
* [x] isActorTalking
* [x] isActorInRoom
* [ ] isActorInTrigger
~~* [ ] isSpineAnimationPlaying~~
* [ ] actorRenderOffset
* [x] actorMasterScale
* [ ] actorSkew
* [ ] objectOffset
* [ ] objectOffsetTo
* [ ] objectOffsetFromTo
* [ ] actorOffset
* [ ] actorOffsetTo
~~* [ ] actorOffsetFromTo~~
* [x] objectScale
~~* [ ] objectScaleTo~~
* [x] objectScaleFromTo
* [ ] objectRotate
* [ ] objectRotateTo
* [ ] objectRotateFromTo
* [x] objectAlpha
* [x] objectAlphaTo
* [x] objectAlphaFromTo
* [x] actorScale
~~* [ ] actorScaleTo~~
* [x] actorScaleFromTo
* [ ] actorRotate
* [ ] actorRotateTo
~~* [ ] actorRotateFromTo~~
~~* [ ] actorAlpha~~
~~* [ ] actorAlphaTo~~
~~* [ ] actortAlphaFromTo~~
* [x] actorRemapAnimation
* [ ] objectAttachToLayer
* [ ] actorColor
* [x] objectColor
* [x] actorCameraOffset
* [ ] createObject
* [x] createTextObject
~~* [ ] objectSetText~~
* [x] deleteObject
* [x] actorProp
* [x] objectProp
* [ ] actorMouthFrames
* [x] actorAttachImage
* [x] actorDetachImage
* [ ] objectAttachEmitter
* [ ] objectDetachEmitter
* [ ] objectStartEmitter
* [ ] objectStopEmitter
* [ ] objectKillEmitter
* [ ] entityAttachSprite
* [ ] entityDetachSprite
* [ ] objectEmitter
* [ ] actorSetScreenSpace
* [x] actorBlendAnimation
~~* [ ] entityRenderGroup~~
~~* [ ] actorAnimationLength~~
* [ ] ~~objectAnimationLength~~
* [ ] actorAnimationTimeScale
~~* [ ] objectAnimationTimeScale~~
* [ ] actorAnimationInterlaced
~~* [ ] objectAnimationInterlaced~~
~~* [ ] objectWindFactor~~

### [ ] SoundLib

* [x] defineSound
~~* [ ] validateSound~~
~~* [ ] loadSoundBank~~
* [x] soundVolume
* [x] soundMute
* [x] playTalkie
* [x] playTalkieAt
* [x] playSound
* [x] playSoundAt
~~* [ ] playSoundVolume~~
* [x] stopSound
* [x] stopLocalSounds
* [x] stopAllSounds
* [x] pauseAllSounds
* [x] soundParam
* [ ] soundListenerAt
* [x] isSoundPlaying
* [x] flushSounds
* [ ] flushLoadingSounds

### Callbacks

* [ ] _receiveKeyDown
* [ ] _receiveKeyUp
* [ ] _receiveRefreshPrefs
* [x] _receiveEnterRoom
* [x] _receiveExitRoom
* [x] _receiveEnterActor
* [x] _receiveExitActor
* [x] _receiveEnterObject
* [x] _receiveExitObject
* [x] _receiveClickedDownAt
* [x] _hoverObject
* [x] _receiveClickedUpAt
* [ ] _receiveClickedUpOffButton
* [ ] _receiveClickedBlocked
* [ ] _receiveClickedDragAt
* [ ] _receiveTouchCanceled
* [ ] _receiveMouseMoved
* [ ] _receiveCameraMoved
* [x] _startSayline
* [x] _doneSayline
* [x] _receiveActorWalkTo
* [x] _receiveActorWalkToAbort
* [ ] _receivePauseAllSounds
* [ ] _receiveActorArrived
* [ ] _sayingLine
* [x] _selectedActorChanged
* [ ] _triggerCallback
* [ ] _receiveStartYack
* [ ] _receiveEndYack
* [ ] _receiveBeginYackChoices
* [ ] _receiveAddYackChoice
* [ ] _receiveShowYackChoices
* [ ] _receiveEndYackChoices
* [ ] _receiveYackSayLine
* [ ] _receiveYackChoice
* [x] receiveStateChange
* [x] _startCutscene
* [x] _endCutscene
* [x] _overrideCutscene
* [ ] _triggerEvent
* [ ] _receivePauseGame
* [ ] _receiveCanPauseGame
* [x] _receiveGameFocus
* [ ] _quitGame
* [ ] _receiveMouseWheel
* [ ] _receiveAnimatonViewer
* [ ] receivePreSaveGame
* [ ] receivePreLoadGame
* [ ] receivePostLoadGame
* [ ] _receivePreSaveGame
* [ ] _receivePreLoadGame
* [ ] _receivePostLoadGame
* [ ] _receiveLoadCheck
* [ ] _receiveSaveCheck
* [ ] _receiveLoadUI
* [ ] _receiveSaveUI
* [ ] _receiveSaveUI2
* [ ] _receiveStartedAnimation
* [ ] _receiveControllerPos
* [ ] receiveAppLayoutDidChange
* [ ] _receiveChangeLanguage
* [ ] receiveCreatedSpine
* [ ] _receiveSwipe
* [ ] _receiveDebugSetting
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