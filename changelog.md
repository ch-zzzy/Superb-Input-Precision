# Changelog

## v1.0.0-prerelease.5

- wave no longer uses tick splitting, it now goes through the same corrections as every other gamemode (the trail is still accurate dw)
- position correction now accounts for collisions with moving blocks, mostly (this also fixes a bug which let the robot double jump sometimes 😂)
- fixed movement being slightly off when clicking or letting go during a head hit, e.g. a ship holding up into a ceiling of blocks (except for F blocks, they're still not supported yet)
- added a small watermark in the top right of the end screen, showing if SIP and/or velocity unrounding (VU) were used
- made debug logs more readable

## v1.0.0-prerelease.4

- fixed clicks on the ground sometimes doing nothing or giving a smaller jump
- to fix that, the position correction now accounts for collisions with the floor, ceiling, and still blocks (you guys actually don't realize how much this alone took, and it's not even finished 😭)
- velocity corrections now account for speed limits, force blocks, and dashes
- more accurate ship and ufo velocity corrections in some cases
- the corrected velocity is no longer lost on swing clicks, ufo clicks, dual mode gravity flips, and teleport orbs with redirect or additive static force
- jumping off an upward slope as ufo now uses the corrected velocity

## v1.0.0-prerelease.3

- fixed the position correction using normal gravity instead of the dash when clicking a dash orb
- fixed the position correction counting movement from before a teleport (spider, spider orbs, teleport orbs)
- the position correction now accounts for force blocks
- sip now gets the tick count and timings from what vanilla actually used instead of assuming 240 tps, so it should work with tps bypasses
- fixed clicks right after a timewarp trigger sometimes being registered too late

## v1.0.0-prerelease.2

- writing pr instead of prerelease apparently doesn't work 🫩

## v1.0.0-prerelease.1

- port to 2.2091, luckily nothing important changed
- fixed some more slight issues with PlayerObject::update rewrite
- fixed velocity unrounding not enabling patches on startup when the setting was already enabled
- fixed velocity corrections from a previous attempt carrying over after respawning
- fixed gd's "phantom" inputs at the start of any attempt breaking stuff for wave
- fixed wave inputs going to the wrong player (or only one player) with p2 bound keys, flipped 2-player controls, and dual mode
- input ratios and velocity corrections now stay accurate with speedhack and timewarp triggers
- velocity corrections are now skipped when the player's velocity isn't what was predicted
- if any player is a wave, all players now use tick splitting for that tick
- input hz is now a double instead of a float, and its minimum has been raised from 60 to 240 (it never did anything below tps anyways)
- getInputQueueWithRatios and setInputQueueWithRatios have been moved from subtickinputs to subtickinputs::api
- getInputQueueWithRatios no longer clamps all inputs to one tick
- pls lmk if you're experiencing any bugs that didn't exist before

---

## v1.0.0-beta.6

- added a yvel adjustment
- fixed a force block issue and some other oversights with PlayerObject::update rewrite

## v1.0.0-beta.5

- removed wave trail drag/draw fix incompatibility marks since i didn't see any major issues (just don't click multiple times in the same frame or whatever)
- made postDv a double

## v1.0.0-beta.4

- forgot header

## v1.0.0-beta.3

- (experimental) added functions for botting compatibility

## v1.0.0-beta.2

- force *enabled* click on steps such that inputs are not always processed on the first tick of the frame (caused issues when there is more than one tick in a frame, e.g. <240fps)

## v1.0.0-beta.1

- merged Subtick Inputs API with this mod, nothing functionally changed

---

## API v0.6.1

- rewrote getGravPerTick (this has been unreleased for like a week or two i forgot ✌️)
- fixed debug logs
- bump geode version

## SIP v0.1.4

- bump api ver
- let api handle cbs/cos disabling

## API v0.6.0

- reworked processInputs again, should hopefully fix the mod doing effectively nothing below 240fps (which kinda defeated the purpose)
- added a setting to force disable CBS+COS from within the API, so dependent mods don't need to handle it
- added isApiEnabled(), deprecated isApiDisabled()
- changed gravity precision to better match vanilla (i'll thoroughly check this someday to find other issues)
- lots of refactoring

## SIP v0.1.3

- changed processQueuedButtons hook priority
- bump geode version
- mark wave trail drag/draw fix as incompatiblities

## API v0.5.0

- restructured the input processing model
- added debug logging
- bump geode version

## SIP v0.1.2

- made Instantaneous Inputs on by default
- used config listeners

## API v0.4.1

- fixed listeners' respective events

## API v0.4.0

- added listeners for the configs similar to geode's listenForSettingChanges
- added updateRotation for tick splits, might fix some wave stuff, might not

## API v0.3.1

- added non-windows support, no velocity unrounding for those platforms for now

## SIP v0.1.1

- added non-windows support

## API v0.3.0

- replaced the y-displacement midhook with a full reimplementation of PlayerObject::update, potential for non-windows support 😮 (backup incase it goes wrong)
- fixed some wave stuff, added subtick collisions for them
- removed the SafetyHook dependency
- general refactoring

## API v0.2.0

- removed processInputs PlayerObject* param
- fixed p2 input doing nothing in non-dual mode

## API v0.1.3

- rounded getGravPerTick to 3dp if velocity unrounding is not enabled

## SIP v0.1.0

- public beta (or alpha? idrk), expect bugs

## API v0.1.2

- updated mod.json and README, and slightly simplified the midhook

## API v0.1.1

- added cheat tag

## API v0.1.0

- public beta (i've barely tested this at all lol)
