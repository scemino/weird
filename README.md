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

`./build_ig.sh`

## TODO

* [ ] fix arena usage
* [ ] fix mem usage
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
* [ ] max width in text
* [ ] parse colors in text
* [ ] font with outlining (only used with "Game Paused")
* [x] add imgui
* [x] draw rectangle with corner radius

## Functions implementation progress

CoreLib:

* [x] setdelegate
~~* [ ] getdelegate~~
* [x] roottable
~~* [ ] suspendthread~~
* [x] print
* [x] sizeof
* [x] array
* [x] error
* [x] dumpvar
* [x] dumpstack
~~* [ ] safeget~~
~~* [ ] clone~~
* [x] point
* [x] pointx
* [x] pointy
~~* [ ] sysexit~~
~~* [ ] dumpupvars~~
~~* [ ] dumptable~~
~~* [ ] tracef~~
~~* [ ] halt~~

VMlib:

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
~~* [ ] loglevel~~
* [ ] addconsolebutton
~~* [ ] watchvar~~
~~* [ ] compilestring~~
* [x] breakwhilerunning
* [ ] breakwhilesound
* [x] breakwhiletalking
* [x] breakwhileyacking
* [ ] breakwhilewalking
* [ ] breakwhileinputoff
* [ ] breakwhileyacking
* [ ] breakwhilecutscene
* [x] breakwhileanimating
* [ ] breakwhilecamera
* [ ] breakuntilevent
~~* [ ] triggerevent~~
~~* [ ] getuserdata~~
* [ ] gameprop
* [x] quitgame
* [ ] _restartgame

Stdlib:

* [ ] hash
* [x] random
* [ ] randomodds
* [x] randomseed
* [x] randomfrom
* [x] distance
* [x] normalize
* [ ] angle
~~* [ ] plot~~
* [x] min
* [x] max
* [x] lerp
* [ ] motor
* [x] clamp
* [x] sin
* [x] cos
* [x] abs
* [x] pow
~~* [ ] ord~~
* [ ] chr
* [x] as_int
* [x] as_float
* [x] as_string
~~* [ ] as_point~~
* [x] regexcompile
~~* [ ] regexmatch~~
* [x] regexcapture
~~* [ ] regexcaptureall~~
* [x] strreplace
* [x] strfind
* [ ] strfindi
~~* [ ] strlines~~
* [x] strsplit
~~* [ ] strseperate~~
~~* [ ] strjoin~~
~~* [ ] strfirst~~
* [x] strlast
~~* [ ] strcount~~
~~* [ ] strlen~~
* [ ] strhash
* [x] strslice
* [x] format
~~* [ ] strlower~~
* [x] strupper
~~* [ ] strfromunicode~~
~~* [ ] strguid~~
* [x] strtime
* [x] strstartswith
* [x] strendswith
* [x] strfill
* [x] strtrim
* [x] arrayappend
* [x] arrayprepend
* [ ] arrayadd
~~* [ ] arrayextend~~
* [x] arrayresize
* [x] arrayfind
* [x] arrayremoveindex
* [x] arrayfindremove
* [ ] arrayinsertbefore
* [ ] arrayinsertafter
* [x] arrayshuffle
~~* [ ] arrayfirst~~
* [ ] arraylast
* [x] arrayremovefirst
* [x] arrayremovelast
* [ ] arrayfilter
~~* [ ] arrayapply~~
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
~~* [ ] microtime~~
* [x] systemtime
* [x] hasuserpref
* [x] setuserpref
* [x] getuserpref
* [x] setprivatepref
* [x] getprivatepref
~~* [ ] addprivatepref~~
* [x] syncprefs
~~* [ ] assetexists~~
* [x] loadtsv
~~* [ ] loadtsvtable~~
* [x] loadtsvarray
* [x] loadarray

GameLib:

* [x] translate
* [ ] setLanguage
* [ ] setLanguageVO
* [ ] getLanguage
* [ ] getLanguageVO
* [ ] reloadLanguage
* [ ] iskeydown
* [ ] joystickPosition
* [ ] joystickVibrate
* [ ] send_key
* [ ] overlayFlashColor
* [ ] overlayLightning
* [ ] overlayColor
* [ ] overlayColorTo
* [ ] roomFadeout
* [ ] screenFadeout
* [ ] roomFadein
~~* [ ] screenFadein~~
* [x] createFont
* [ ] fontAddImage
* [ ] fontProps (spacing, baseLine, lineSpacing, indent)
* [ ] fontProp
* [ ] roomForID
~~* [ ] objectForID~~
~~* [ ] actorForID~~
~~* [ ] flipDir~~
* [ ] refreshUI
* [ ] inputState
* [ ] startYack
* [ ] endYack
~~* [ ] endCutScene~~
* [ ] pauseYack
* [ ] yackChoice
* [x] cutscene
* [x] inCutscene
* [ ] inYack
* [ ] cutsceneDoOverride
* [ ] yackDoOverride
* [ ] freezeGame
* [ ] pauseGame
* [ ] gameFullscreen
* [ ] stringToKey
* [ ] keyToString
* [ ] quickMessage
* [ ] cameraShake
* [ ] saveGame
* [ ] loadGame
* [ ] copyGame
* [ ] isSavegame
~~* [ ] interp~~
~~* [ ] fastClear~~
~~* [ ] emulateScreen~~
~~* [ ] shaderProps~~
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
~~* [ ] analyticsEvent~~
~~* [ ] adhocEvent~~
~~* [ ] debugError~~
~~* [ ] debugFatal~~
~~* [ ] debugCrash~~

RoomLib:

* [x] defineRoom
* [x] enterRoom
* [x] roomToScreen
* [x] screenToRoom
* [ ] cameraFollow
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
~~* [ ] findObjectAt~~
~~* [ ] findActorAt~~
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
* [ ] roomprop
* [ ] preloadRoom
* [ ] preloadSheet
* [ ] roomWindAngle
* [ ] roomWindSpeed

ImageLib:

* [x] createImage
* [x] createTextImage
* [x] createRectImage
* [x] createLineImage
* [ ] imageName
* [x] imageReplaceText
* [x] deleteImage
~~* [ ] detachImage~~
~~* [ ] deleteImagesChildren~~
* [x] imageScale
* [x] imageScaleFromTo
~~* [ ] imageQuickPop~~
~~* [ ] imageTextDropShadow~~
* [ ] imageTextOutline
~~* [ ] imageTextStrikethrough~~
* [ ] imageRotate
* [x] imageSize
* [x] imageAt
* [x] imageMoveFromTo
* [ ] imageAlign
~~* [ ] imageFilter~~
* [x] imageAlpha
* [x] imageAlphaFromTo
* [x] imageColor
* [ ] imageWiggle
* [ ] imageOffsetNoise
~~* [ ] imageScissor~~
* [x] imageSort
* [x] imageHide
* [x] imageTouchable
* [ ] imageClampToScreen
* [x] imageParentChild
* [x] imagePushPopFrozen
~~* [ ] imagePushPopHidden~~
* [x] isImageValid
~~* [ ] isImageHidden~~
* [ ] findButtonAt
* [x] createButton
* [ ] buttonAdjust

EntityLib:

* [ ] objectState
* [ ] playAnimation
* [ ] isAnimationPlaying
* [ ] actorAnimationPlaying
* [ ] playRandomLoop
* [ ] actorHasAnimation
* [ ] sayLine
* [ ] actorStopTalking
* [x] actorAt
* [x] objectAt
* [ ] actorRoom
* [ ] actorRoomScale
* [ ] createActor
* [ ] createSpineActor
* [ ] actorCostume
* [ ] actorSpineCostume
* [ ] actorSpineSkin
* [ ] preloadActor
* [ ] preloadSpine
* [ ] preloadEmitter
* [ ] actorSpineAttachment
* [ ] actorHideLayer
* [ ] actorShowLayer
* [ ] actorWalkTo
* [ ] actorMoveFromTo
* [ ] objectMoveFromTo
* [ ] actorWalkForward
* [ ] actorFastWalk
* [ ] actorStopWalking
* [ ] actorStand
* [ ] actorFace
* [ ] actorFacing
* [ ] actorLockFacing
* [ ] actorTurnTo
* [ ] setSelectedActor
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
* [ ] objectTargetPos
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
* [ ] isActorTalking
* [ ] isActorInRoom
* [ ] isActorInTrigger
* [ ] isSpineAnimationPlaying
* [ ] actorRenderOffset
* [x] actorMasterScale
* [ ] actorSkew
* [ ] objectOffset
* [ ] objectOffsetTo
* [ ] objectOffsetFromTo
* [ ] actorOffset
* [ ] actorOffsetTo
* [ ] actorOffsetFromTo
* [x] objectScale
* [ ] objectScaleTo
* [x] objectScaleFromTo
* [ ] objectRotate
* [ ] objectRotateTo
* [ ] objectRotateFromTo
* [x] objectAlpha
* [x] objectAlphaTo
* [x] objectAlphaFromTo
* [x] actorScale
* [ ] actorScaleTo
* [x] actorScaleFromTo
* [ ] actorRotate
* [ ] actorRotateTo
* [ ] actorRotateFromTo
* [ ] actorAlpha
* [ ] actorAlphaTo
* [ ] actortAlphaFromTo
* [ ] actorRemapAnimation
* [ ] objectAttachToLayer
* [ ] actorColor
* [ ] objectColor
* [ ] actorCameraOffset
* [ ] createObject
* [x] createTextObject
~~* [ ] objectSetText~~
* [x] deleteObject
* [x] actorProp
* [x] objectProp
* [ ] actorMouthFrames
* [ ] actorAttachImage
* [ ] actorDetachImage
* [ ] objectAttachEmitter
* [ ] objectDetachEmitter
* [ ] objectStartEmitter
* [ ] objectStopEmitter
* [ ] objectKillEmitter
* [ ] entityAttachSprite
* [ ] entityDetachSprite
* [ ] objectEmitter
* [ ] actorSetScreenSpace
* [ ] actorBlendAnimation
* [ ] entityRenderGroup
* [ ] actorAnimationLength
* [ ] objectAnimationLength
* [ ] actorAnimationTimeScale
* [ ] objectAnimationTimeScale
* [ ] actorAnimationInterlaced
* [ ] objectAnimationInterlaced
* [ ] objectWindFactor

SoundLib:

* [ ] defineSound
* [ ] validateSound
* [ ] loadSoundBank
* [ ] soundVolume
* [ ] soundMute
* [ ] playTalkie
* [ ] playTalkieAt
* [ ] playSound
* [ ] playSoundAt
* [ ] playSoundVolume
* [ ] stopSound
* [ ] stopLocalSounds
* [ ] stopAllSounds
* [ ] pauseAllSounds
* [ ] soundParam
* [ ] soundListenerAt
* [ ] isSoundPlaying
* [ ] flushSounds
* [ ] flushLoadingSounds

## callbacks

~~_receiveKeyPress~~
* [ ] _receiveKeyDown
* [ ] _receiveKeyUp
~~_receiveScancodePress~~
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
* [ ] _startSayline
* [ ] _doneSayline
* [ ] _receiveActorWalkTo
* [ ] _receiveActorWalkToAbort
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
~~_receiveIsOnStartScreen~~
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