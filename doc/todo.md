## TODO

* [ ] clean code
* [ ] shaders
* [ ] improve savegame screenshot when filters will be applied
* [ ] be more consistent in naming types, functions
* [ ] inputs
  * [ ] gamepad
  * [ ] touch
  * [x] keyboards
* [x] achievements
* [x] font with outlining
* [x] fix arena usage
* [x] fix mem usage
* [x] sound
* [x] savegames
  * [x] save thumbnail
  * [x] save yack
  * [x] save savegame info
  * [x] save game scene
  * [x] save globals
  * [x] save rooms
  * [x] save actors
  * [x] save inventory
  * [x] load savegame info/game scene/globals/rooms/actors/inventory/yack
* [x] format code
* [x] compile with C99
* [x] fix warnings
* [x] emitters
* [x] sprite animation
* [x] yack
* [x] walkboxes
* [x] actor scaling
* [x] actors
* [x] spine animation
* [x] max width in text
* [x] parse colors in text
* [x] add imgui
* [x] draw rectangle with corner radius

## Known Bugs

* [ ] crash in _receiveAchievement with fontProp not implemented
* [ ] SecretAltar wheel doesn't work
* [ ] Stan is in front of the table at the camp
* [x] mouse cursor should not go outside the scene
* [x] system cursor should be invisible
* [x] Savegame images are not updated
* [x] framedPicture icon is not correct in inventory
* [x] Bob texts don't disappear
* [x] startYack(guybrush, this, "Scroo:open_door") crash
* [x] we should have 2 parrots in museum
* [x] we should have a bird in scorbut island
* [x] incorrect yardarm's position (prop)
* [x] sometimes actor is walking too fast
* [x] Bob is not at the correct position
* [x] wally's door is initially damaged
* [x] Carla is stuck near her bedroom
* [x] waiting for an event that never occurs
* [x] The hint book does not work
* [x] random crash in savegame_create_save_dictionary
* [x] when loading a savegame, actors are not visible
* [x] carla: I need more than that (text don't vanish)
* [x] entity is null when executing SpringTrap.yack:

```dinky

foreach (local obj in [Trap.rustlingPlantsVine, Trap.rustlingPlantsBack,
Trap.rustlingPlantsFore, Trap.rustlingPlantSoloA]) {
playAnimation(obj, [\"trap_retract\", \"idle_pretrap\"], LOOPING)
}
```

* [x] invalid layers drawing in LeAnchor
* [x] there is no swim animation in volcano beach
* [x] in belowcliff after the cutscene, the input is not restored
* [x] walkpath has only a blue background
* [x] stack overflow in opensafe
* [x] bug in bellafischer cutscene
* [x] crash in staring contest:

```dinky
  for (local i = 1..3) {
    local actr = roottable()["brrrmudian"+i]
    local _cheer_sid = []
    breaktime(random(0.0,0.4))
    actorAnimationTimeScale(actr, random(0.9,1.1))
    playAnimation(actr, ["contests/clap_start", "contests/clap_loop"], LOOPING)
  }
```

* [x] text not transformed: ""@34490:GUYBRUSH:{point}Look behind you, a three-headed monkey?""
* [x] wrong yack text color
* [x] ++::_g_eating_contest_fish crash
* [x] variable above_seafloor not found in arrayfilter
* [x] impossible to enter courthouse
* [x] crash with a door as arg in enterRoom
* [x] crash when talking to the queen in french, character U+00D4 (212) (0xC394)
* [x] crash when talking to stan in brrrmuda
* [x] inventory items are not animated
* [x] seamap don't show text in the correct language
* [x] crash when evaluating: CustomsForm.form_lines_checked?[0]
* [x] crash: createImage with 3 arguments
* [x] crash when combining elaine photo with guybrush photo
* [x] createImage with sheet null cant' find image
* [x] there is a breakpoint OP in AbandonedShip.dinky (TRBBOOKYBJSHHRVE, PC=24)
* [x] infinite loop in NewLeadersMonkeyHead.yack with multiple next_catch_phrase
* [x] invalid 'this' in grabSkullSentence
* [x] credits don't work anymore
* [x] LeDiary texts is out of the book's bounds
* [x] LeDiary texts is always in english
* [x] crash when reading LeChuck LeDiary
* [x] in settings, checkboxes don't work anymore
* [x] tab key doesn't work in game
* [x] in control settings, texts are not in the good locations
* [x] bug in Elaine.yack with goodbye_counter++
* [x] bug in yack with block containing statements not table statements
* [x] invalid layer -2 in Dock
* [x] invalid color icon in settings
* [x] can't hear any sound
* [x] autosavegame crashes
* [x] hover text is visible during cutscene
* [x] vendor text bubble not visible
* [x] string format
* [x] weird spine render sometimes (ex: guybrush on the bench)
* [x] cannot grab inventory item just by clicking on it and move mouse
* [x] actor glitch when turning
* [x] invalid direction of boybrush on the bench
* [x] dialog choices hit tests are incorrects
* [x] some texts are outside the bubbles
* [x] weird spine render sometimes (ex: duck)  
* [x] missing attach emitter for sleeping pirate
* [x] settings are no more visible
* [x] sometimes we can't open the restroom with the key
* [x] actor facing is incorrect in ScurvydogShack
* [x] icons in texts are not positionned correctly
* [x] Variable not found: RANDOM
* [x] crash in createRectImage with dictionary as third parameter
* [x] text should be over the bubble not behind
* [x] cannot drag an inventory object
* [x] Invalid types for INDEX: 0 and 1 in positionHoverText
* [x] missing icons in text
* [x] restroomKey position when in inventory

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

### [ ] VMlib

* [ ] addconsolebutton
* [ ] gameprop
* [x] _restartgame
* [x] threadpause
* [x] threadpauselocal
* [x] threadpauseable
* [x] breakwhilesound
* [x] breakwhileinputoff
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

### [] Stdlib

* [ ] appendfile
* [x] motor
* [x] arrayfilter
* [x] arrayrsort
* [x] randomodds
* [x] hash
* [x] chr
* [x] strfindi
* [x] arraylast
* [x] arrayinsertafter
* [x] arrayinsertbefore
* [x] arrayadd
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

### [ ] GameLib

* [ ] reloadLanguage (debug)
* [ ] joystickPosition
* [ ] joystickVibrate
* [ ] send_key
* [ ] refreshUI
* [ ] quickMessage
* [ ] copyGame
* [ ] isPreloading
* [x] fontProp
* [x] stanOverlayImage
* [x] lightingFilter
* [x] achievementProgress
* [x] markAchievement
* [x] defineAchievement
* [x] distortionFilter
* [x] spyglassFilter
* [x] fontProps (spacing, baseLine, lineSpacing, indent)
* [x] keyToString
* [x] overlayFlashColor
* [x] overlayLightning
* [x] iskeydown
* [x] emitterProp
* [x] pauseYack
* [x] endYack
* [x] yackDoOverride
* [x] overlayColor
* [x] loadGame
* [x] saveGame
* [x] walkboxSettings
* [x] inYack
* [x] startYack
* [x] yackChoice
* [x] gameFullscreen
* [x] pauseGame
* [x] freezeGame
* [x] cameraShake
* [x] roomForID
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

### [ ] RoomLib

* [ ] clampInWalkbox
* [ ] preloadRoom
* [ ] preloadSheet
* [x] cameraShipMotion
* [x] cameraStopShipMotion
* [x] roomLayer
* [x] roomLightEnable
* [x] ambientLight
* [x] cameraBounds
* [x] roomSize
* [x] findAllActors (in TesterTron3000)
* [x] cameraOffset
* [x] cameraOffsetFromTo
* [x] cameraRotate
* [x] cameraRotateFromTo
* [x] walkboxHidden
* [x] cameraMagnetEnabled
* [x] cameraMoveTo
* [x] findActorObjectAt
* [x] roomWindAngle
* [x] roomWindSpeed
* [x] findObjectsAround
* [x] isCameraMoving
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

### [ ] ImageLib

* [ ] imageName
* [x] imageTextOutline
* [x] imageAlign
* [x] buttonAdjust
* [x] imageOffsetNoise
* [x] findButtonAt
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

### [ ] EntityLib

* [ ] preloadActor
* [ ] preloadSpine
* [ ] preloadEmitter
* [x] actorSpineAttachment
* [x] actorScaledWalkSpeed
* [x] objectAttachToLayer
* [x] objectKillEmitter
* [x] objectStartEmitter
* [x] objectDetachEmitter
* [x] createObject
* [x] actorSkew
* [x] isActorInTrigger
* [x] actorColor
* [x] objectUseLighting
* [x] actorUseLighting
* [x] playRandomLoop
* [x] objectState
* [x] objectEmitter
* [x] objectAttachEmitter
* [x] actorMouthFrames
* [x] actorWalkForward
* [x] actorAnimationTimeScale
* [x] actorAnimationInterlaced
* [x] objectCenterPos
* [x] actorDistanceTo
* [x] actorPos
* [x] objectMoveFromTo
* [x] objectHotspot
* [x] actorUsePos2
* [x] objectUsePos2
* [x] isActor
* [x] objectOffsetTo
* [x] actorOffsetTo
* [x] actorUseWalkboxSet
* [x] objectZSort
* [x] actorZSort
* [x] actorHotspot
* [x] isActorWalking
* [x] objectOffset
* [x] objectOffsetFromTo
* [x] actorOffset
* [x] actorRenderOffset
* [x] objectPosition
* [x] actorPosition
* [x] actorSetScreenSpace
* [x] objectUseDir
* [x] objectUseDir2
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

### [x] SoundLib

* [x] soundListenerAt
* [x] flushLoadingSounds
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

### Callbacks

* [ ] _receiveClickedBlocked
* [ ] _receiveClickedDragAt
* [ ] _receiveTouchCanceled
* [ ] _receiveAnimatonViewer
* [ ] _receiveControllerPos
* [ ] _receiveSwipe
* [x] _receiveMouseMoved
* [x] _receiveMouseWheel
* [x] receivePreSaveGame
* [x] _receivePreSaveGame
* [x] _receiveSaveUI2
* [x] _receiveSaveUI
* [x] receivePostLoadGame
* [x] _receivePostLoadGame
* [x] _receiveKeyDown
* [x] _receiveKeyUp
* [x] _receiveClickedUpOffButton
* [x] _receivePauseAllSounds
* [x] _quitGame
* [x] _receiveChangeLanguage
* [x] _triggerEvent
* [x] _receiveEndYackChoices
* [x] _receiveYackChoice
* [x] _receiveStartYack
* [x] _receiveEndYack
* [x] _receiveBeginYackChoices
* [x] _receiveAddYackChoice
* [x] _receiveShowYackChoices
* [x] _receiveYackSayLine
* [x] _receiveInputStateChange
* [x] _receivePauseGame
* [x] _receiveCanPauseGame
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

## Misc

* opcode FCALL/CALL with a native function is patched to OP_CALL_NATIVE or OP_FCALL_NATIVE with the native function index and params count encoded in the opcode, so that next time this call is executed it will directly call the native function without needing to go through this resolution process again
* thread states:
  - 0xca: suspended
  - 0xcb: running
  - 0xcc: return has been hit
  - 0xcd: call in progress
  - 0xce: hit breakpoint