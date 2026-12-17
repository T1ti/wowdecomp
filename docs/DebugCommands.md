# Debug and developer commands

This page lists the console commands, CVars and Lua functions that only exist when the client is built with
`WOWDECOMP_DEBUG_FEATURES` or `WOWDECOMP_TOOL_FEATURES`. They come from debug code that was stripped from the 3.3.5
retail build. Most were recovered from 0.5.3, where the code was still compiled in.

Retail console commands (`port`, `worldport`, `perf` and the like) are not listed here. They are always compiled.

Status values:

- **works**: implemented.
- **no-op**: implemented, but does nothing on purpose (same as 0.5.3).
- **stub**: registered, but the handler is still a TODO.
- **flag only**: sets a world flag that nothing reads yet.
- **untested**: implemented and built, not yet tried in game.

Open the console with the `~` key (`²` on AZERTY keyboards).

## Rendering / graphics device (`WoW/Source/Client_Debug.cpp`, DEBUG)

| Command | Status | Notes |
|---|---|---|
| `light` | works | Toggles lighting. |
| `fog` | works | Toggles fog. |
| `DepthTest` | works | Toggles the depth test. |
| `DepthSet` | works | Toggles depth writes. |
| `culling` | works | Toggles back-face culling. |
| `dblbuffer` | works | Toggles double buffering. |
| `resxy`, `resmode`, `bitdepth`, `3dapi` | no-op | Empty in 0.5.3 too. |
| `showbounds [box]` | works | Toggles the bounding sphere, or the box with `box`, on the tracked object's model, or on the player's model if nothing is tracked. Uses the Gxu debug-draw module. |
| `showhittest` | works | Toggles the geometry object picking tests (half transparent red) on the tracked object's model, or on the player's model if nothing is tracked. From 0.8 and 0.9.1, which registered it (0.5.3 did not). Their models had separate hit-test shapes; the M2 format has none, and 3.3.5 picks an object by its model's skinned render triangles (skipping batches flagged not to be hit-tested), so that is what it shows. The collision mesh has its own display (`showCollision`). |
| `showunselectable [red green blue]` | untested | Draws the geometry cursor picking skips (M2 batches flagged no-hit-test) on the tracked object's model, or the player's, half transparent, in yellow or the given color (0..255 each); again with no color turns it off. 0.5.3 recolored such geosets in `ModelShowUnselectable`, which nothing called; the command name is the port's. |
| `loc`, `dloc`, `tloc` | stub | Prints or sets the player location. |
| `facing`, `dfacing` | stub | Prints or sets the facing. |
| `drawlog`, `animlog` | stub | M2 render/animation logs (0.5.3 wrote RenderLog.txt and AnimLog.txt). |
| `motionBlend`, `mem`, `forceanim`, `resetanim`, `dirwtf` | stub | |
| `debugTargetInfo` (CVar) | stub | No callback yet. |
| `showGUIDs` (CVar) | stub | No callback yet. |
| `ErrorFileLog` (CVar) | stub | |

## World (`WoW/Source/WorldClient/World_Debug.cpp`, DEBUG)

| Command | Status | Notes |
|---|---|---|
| `showTerrain` | works | Toggles terrain. |
| `showDoodads` | works | Toggles doodads. |
| `showMapObjs` | works | Toggles WMOs. |
| `showMapObjLight` | works | Toggles WMO lighting. |
| `showMapObjTex` | works | Toggles WMO textures. |
| `waterShow` / `showWater` | works | Toggles water. |
| `showPortals` | works | Draws WMO portals. |
| `portalVis` | works | Toggles portal culling. |
| `showTris` | works | Wireframe. |
| `showNormals` | works | Also draws the WMO vertex normals (3.3.5 `CMapObj::RenderNormals`, the 0.9.1 `RenderGroupNormals`). |
| `showQuery` | works | Draws the world collision queries (3.3.5 `TestQueryAdd`, the 0.9.1 `TestQueryRender`). |
| `proj` | works | |
| `detailDoodadTest` | works | |
| `showCollision` | works | Draws the collision mesh (translucent triangles and red face normals) of every drawn M2 that has collision data. |
| `showAABoxes` | works | Draws the collision box (translucent cyan) of every drawn M2 that has collision data. 0.5.3 called this "Terrain doodads AA Box visuals". |
| `showMapObjBSP` | untested | Toggles the 0.5.3 / 0.9.1 WMO BSP display (`CMapObj::RenderGroupBsp`): every WMO group draws its faces by kind, lit and untextured. Render faces are green, detail faces blue, and collision faces translucent red over them. Port addition: `showMapObjBSP collision`, `detail`, `render`, `transition` or `collidable` draws the faces one of the 3.3.5 face renderers selects over the normal rendering (the release build has those renderers but never selects them; on their own they draw only the selected faces, which leaves the rest of the WMO invisible), and `showMapObjBSP normal` goes back to normal rendering. Picking a mode turns the BSP display off; turning the BSP display on overrides the mode. The detail and collision passes are drawn with a small depth bias so that faces lying on other faces don't z-fight. |
| `debugBSP` | flag only | No client reads the bit: 0.5.3 sets it and nothing tests it, and by 0.9.1 the bit had become `CMap::enableTriangleStrips`. |
| `showCrappyBatches` | flag only | No client reads the bit: in 0.5.3 only this command tests it, and nothing in 3.3.5 does. |
| `debugZones` | untested | Draws the terrain outside the player's zone plain white, untextured, as 0.9.1 did. 0.9.1 got the zone map from the server (message 11, one byte per world cell), which 3.3.5 does not have. The port compares the top-level zone of each chunk's area (`AreaTable` parent chain) with the player's zone instead. |
| `groupOnly` | untested | Toggles drawing only the WMO group the camera is in: the portal recursion limit (0.5.3 `CMapObj::maxRLevel`, 3.3.5 `s_maxPortalDepth`) between 0 and 10. |
| `mapObjLightMode` | no effect | Prints the 0.5.3 messages (vertex light / lightmaps) and changes nothing: 0.5.3 toggled an enables bit nothing read, which 3.3.5 reuses for footprints, so the port keeps a flag of its own. |
| `waterMaxLOD`, `waterWaves`, `waterSpecular` | no effect | Store a number (`waterMaxLOD` clamped to 0..4), as 0.5.3 did; nothing in 0.5.3 read those values, and 3.3.5 water has nothing like them. |
| `enumTextures`, `enumTextureGxCache` | stub | |

0.5.3 compiled some of these handlers without registering them (`showTerrain` and the commands after it in
`World_Debug.cpp`). Their command names were made up from the handler names.

## Sky (`WoW/Source/WorldClient/DayNight_Debug.cpp`, DEBUG)

| Command | Status |
|---|---|
| `SkyShow` | untested: `SkyShow 1` shows the sky, anything else hides it (sky, sun, moons, stars, glares; 3.3.5 `DNInfo::m_showSky`) |
| `SkyCloudLayers` | untested: 0 or 1 cloud layers; 3.3.5 has a single layer, so this turns the clouds off or on (`DNClouds::m_enabled`) |
| `SkyCloudDensity` | untested: overrides the cloud density, 0..1; 0 gives it back to the sky data |

## Units / combat (`WoW/Source/Object/ObjectClient/Unit_C_Debug.cpp`, DEBUG)

| Command | Status | Notes |
|---|---|---|
| `DebugTargetPath` (CVar) | works | When set to 1, draws the movement path of the locked target and of the player, as 0.5.3 did (no later client has it). Flying (Catmull-Rom) splines, including taxi flights: green spheres at the control points and a white line along the curve. Ground moves: circles projected on the ground, green at the start and red at every spline point, 1 yard across as in 0.5.3 (no spheres or line in 0.5.3). The port centers the circles on the ground below each point and adds small green spheres inside the circles at the path points (half spheres on the ground) and a white line from start to end draped on the ground. The last path stays drawn after the unit stops, as in 0.5.3. Port addition: while the player rides a boat or zeppelin, its path on the current map is drawn like a flight path. |
| `CombatDebugForceActionOn` / `Off` | stub | |
| `CombatDebugForceActionOtherOn` / `Off` | stub | |
| `CombatDebugShowFlags` | stub | |
| `DumpDeathHoldLogs` | stub | |
| `playercombatlogdebug` | stub | |
| `showEffectsStandalone` (CVar) | stub | |
| `animDebug` | works | Makes the locked target the anim debug target (no target: off), from 0.8. Every animation its model starts is printed to the console, with the 0.8 wording: `**** <time> "<unit>" "<anim>" playing [on bone "<key bone>"]`, with the 0.8 key bone names (the wheel bones, which 0.8 lacked, are named after the 3.3.5 enum). When the model lacks the animation, a `doesn't have "<anim>", falling back to "<anim>"` line comes first. The command name is the port's; 0.8 had the setter without a command. Its queueing and interrupting lines are not ported, because they came from the 0.8 unit animation queue, which 3.3.5 does not have. |

## Camera (`WoW/Source/UIUtil/Camera_FirstPerson.cpp`, DEBUG)

First-person arms in the manner of the Elder Scrolls games, with no Blizzard counterpart. All names are the port's.
In 3.3.5 the player is hidden once the camera is fully zoomed in. While it is hidden, a copy of the player model is
drawn after the world with its own projection and a cleared depth buffer, so it never clips into walls:

- it plays what the player plays (each frame it takes the real model's bone animation state);
- its head and legs are collapsed; it keeps only hand items, elbow pieces and hand spell effects (no shoulders,
  helm, cloak, sheathed weapons or chest and head effects), and it is rebuilt when equipment, sheathing or spell
  effects change;
- as in Skyrim, the hands are raised only with weapons drawn, in combat, or during an action animation
  (attack, parry, block, cast, channel, shot, special) or an interaction animation (loot, kneel, use, work,
  eat, fishing, carry); otherwise they drop out of view;
- during an interaction the camera lowers by as much as the hidden body's chest drops below its rest height
  (kneeling to loot brings the view down), blended in and out;
- the hands are kept in view: WoW animations swing the hands far outside a first-person view, so during an
  action the hand position the animation gives (relative to its shoulder, measured from a half-raised neutral
  offset) is mapped into a framed zone in front of the camera (a resting point plus a scaled share of the
  motion, clamped to the screen). Between actions (ready stances, standing, running) the hands hold a guard
  pose low in the frame, the weapon angled forward and up (a bow upright). The target is smoothed, and the
  upper arm and forearm are turned to reach it (two-bone IK; the elbow bends down and outward). The wrist is turned back
  so the hand keeps the orientation the animation gives it relative to the body: weapons point where the
  animators aimed them, not up at the camera. Two hands close together (two-handed weapons, bows) move as a
  pair;
- hand spell effects are scaled down and faded, since they sit much closer to the eye than in third person;
- hiding the player also hides every effect attached to it, so a second copy stands at the real body's place
  with all its geosets off, keeping only the body effect attachments (base, torso, hips, knees, feet,
  specials), drawn with the world depth before the arms;
- it is anchored to the camera and follows the view pitch; the anchor rides with the animated chest, position
  and rotation, so the torso stays out of view when the body bends or lunges.

Mounts, vehicles, taxis, death and the telescope view keep the 3.3.5 behaviour. The defaults were tuned on
`Character\Human\Male\HumanMale.M2`; other models need the bones `Head`, `SpineLow`, both shoulders and arms
with a hand attachment.

FOV values use the camera FOV scale: 3.3.5 uses 90, and the vertical angle is 0.6 times the value (54 degrees).

| CVar | Status | Notes |
|---|---|---|
| `firstPersonArms` | untested | 1 (default) shows the arms in first person. |
| `firstPersonArmsIK` | untested | 1 (default) keeps the hands framed; 0 plays the raw animation (always raised). |
| `firstPersonArmsAlwaysRaised` | untested | 1 keeps the hands raised out of combat with weapons sheathed (default 0). |
| `firstPersonBodyEffects` | untested | 1 (default) shows the spell effects attached to the hidden body. |
| `firstPersonArmsHandDistance` | untested | Resting hand distance in front of the camera, in yards (default 0.55). Higher makes the hands smaller. |
| `firstPersonArmsHandSpread` | untested | Resting hand distance from the centre line, in yards (default 0.33). |
| `firstPersonArmsHandHeight` | untested | During actions, the height a half-raised animated hand maps to, in yards (default -0.17). |
| `firstPersonFollowKneel` | untested | How much the camera lowers with the body during interactions, 0 to 1 (default 1). |
| `firstPersonArmsClearCenter` | untested | 1 (default) keeps the hands out of a zone around the crosshair (about 26 degrees each side, from 13 degrees below the centre up past the top): a single hand is pushed outward (or down when low), two hands together straight down. |
| `firstPersonArmsGuardHeight` | untested | Guard pose hand height relative to the camera, in yards (default -0.20). |
| `firstPersonArmsMotion` | untested | Share of the animated hand motion shown during actions (default 1). Lower is calmer, higher is livelier. |
| `firstPersonArmsSmoothing` | untested | Hand smoothing time constant in seconds (default 0.04, 0 off). |
| `firstPersonArmsHandKeep` | untested | How much the hands keep their animated orientation, 0 (follow the forearm) to 1 (default 0.85). |
| `firstPersonArmsEffectScale` | untested | Size of the hand spell effects (default 0.5, 1 as in third person). |
| `firstPersonArmsEffectAlpha` | untested | Opacity of the hand spell effects (default 0.75, 1 as in third person). |
| `firstPersonArmsFov` | untested | FOV of the arms pass (default 80, 48 degrees vertical). |
| `firstPersonWorldFov` | untested | World FOV while the arms are shown (default 0 keeps the camera FOV). |
| `firstPersonArmsForward` | untested | Camera position forward of the eye point, in yards (default -0.20, behind). |
| `firstPersonArmsRight` | untested | Camera position right of the eye point, in yards (default 0). |
| `firstPersonArmsUp` | untested | Camera position above the eye point, in yards (default 0). |
| `firstPersonArmsLean` | untested | Body lean back about the eye, in degrees (default 0). |
| `firstPersonArmsEyeForward` | untested | Eye point forward of the head bone pivot, in model units (default 0.08). |
| `firstPersonArmsEyeUp` | untested | Eye point above the head bone pivot, in model units (default 0.10). |
| `firstPersonArmsFollowBody` | untested | How much the view moves with the animated chest position, 0 to 1 (default 1). |
| `firstPersonArmsFollowTorso` | untested | How much the view turns with the animated chest rotation, 0 to 1 (default 1). |
| `firstPersonArmsNearClip` | untested | Near clip of the arms pass, in yards (default 0.02). |

## Sound (`WoW/Source/SoundInterface/SndDebug.cpp`, DEBUG)

| Command | Status |
|---|---|
| `SndDebugPingSound` | stub |
| `SndDebugRoomType` | stub |
| `env` | stub |
| `envlist` | stub |

## UI (DEBUG)

| Command | File | Status |
|---|---|---|
| `PLightEnable`, `PLightInfo`, `PLightOmni`, `PLightAmbColor`, `PLightAmbIntens`, `PLightDirColor`, `PLightDirIntens`, `PLightDirPos` | `UIUtil/PortraitButton_Debug.cpp` | stub. Portrait lighting. |
| `showsmartrects` (CVar) | `UIUtil/SmartScreenRect_Debug.cpp` | stub |
| `SeeIfWorldFrameSucks` | `Ui/WorldFrame_Debug.cpp` | stub |

## Tool build (`WOWDECOMP_TOOL_FEATURES`)

| Command | File | Status | Notes |
|---|---|---|---|
| `debugDrawTest` | `Ui/WorldFrame_DebugDrawTest.cpp` | works | Toggles a test scene in front of the player that exercises the Gxu debug-draw module: every shape and style, sphere LODs, lines, an oriented box, a texture and text. |

## World editor (`WowEdit/`, tool build)

The standalone editor uses 8.1 terrain overlay and brush shaders rewritten for Shader Model 3. It compiles them at runtime and requires a Direct3D 9 or 9Ex device and d3dcompiler_47.dll. Shader build errors appear in the editor console.

The tool build makes `WowEdit64.exe`, an MFC application (`Tools/WowEditApp`, MFC in a shared DLL, so Visual Studio needs the "C++ MFC for latest build tools" component) around the editor core in `WowEdit/` (`WowEdit/Source/App/WowEditEngine.h`). It is a single-document application: the document is the open map, the view holds the engine's 3D window, and the frame is laid out as Blizzard's WoWEdit: the menu bar (Project, Edit, View, Terrain, World, Spawning, State Control, Text, Spells, Items, Misc, Help), three docked toolbars (main along the top, tools down the left, display toggles along the bottom), and the status bar with the frame rate. The toolbar icons come from Kaev/WoWEdit.GUI (`Tools/WowEditApp/res/README.md`); WoWEdit's buttons the editor does not have yet are shown disabled. The engine keeps the main loop and shares the client's archive, graphics, and world services: its device window is a child of the view (`GxSetHostWindow`), and its message pump runs MFC's message translation (`OsGuiSetMessageFilter`) and idle updates. It renders the world around a free camera.

- **Settings:** `WowEdit.ini` next to the exe, written with defaults on the first run. `DataPath` is the game's `Data` folder (or the folder holding it; empty means the exe's folder). `MapId` and `StartX/Y/Z` set the map and camera position at start, and are saved on exit. The editor keeps its own cvars in `WTF\WowEdit.wtf` in the game folder (always windowed), apart from the game's `Config.wtf`. The window placement and the control bar layout are also kept in WowEdit.ini.
- **Camera:** hold the right mouse button and move the mouse to look (the cursor stays visible and free, and the view turns at its pace), W/A/S/D (or the arrow keys) to move, E/Q up and down, Shift for four times the speed, mouse wheel to change the speed. With View > AZERTY Movement Keys (or `Keyboard=AZERTY` in WowEdit.ini; empty detects the layout) the keys are Z/Q/S/D, E up and A down.
- **Maps:** the document is the project, the 3.3.5 data ("World of Warcraft Editor - Data 3.3.5"). Project > World Tool (Ctrl+O, the globe at the left of the main toolbar) shows the World window: Map.dbc's maps, the one open selected; Open or a double click opens another. Map 0 starts at Northshire; other maps start over the middle of their terrain, dropped onto the ground once it loads.
- **View:** View > Display and the display toolbar along the bottom hold toggles named after WoWEdit's bottom toolbar (wowdev.wiki/WoWEdit): Game View (match in-game view), Grid, Area IDs, Impassable, Terrain, Shadows, Fog, Doodads, Detail Doodads, WMOs, Water, Sky, Particulates, Wireframe, Normals, Collision (debug build) and Markers. Grid draws chunk and tile lines. Wireframe adds cells and diagonals over the textured ground. Area IDs colors terrain chunks by area and labels the area under the cursor. Markers draws sample spawn points and paths near the editor camera. Fog starts off, and the WDL horizon goes with it (without fog it is a flat white band). View > Time of Day and the clock drop-down on the main toolbar set the time of day (dawn, noon, dusk, midnight).
- **Camera commands** (`WowEdit/Source/App/WowEditCameraTools.h`, port addition, so that agents and scripts can drive the view):

  | Command | Notes |
  |---|---|
  | `camPos` | Prints the camera (map, position, yaw/pitch in degrees, ADT tile and chunk, PM4 grid cell) and writes it to `WowEditCamera.txt` next to the exe. |
  | `camGoto x y z [yaw [pitch]]` | Moves the camera; yaw counterclockwise from +X (north), pitch up from the horizon, degrees. |
  | `camFace yaw pitch` | Turns the camera. |
  | `camTile x y [above [pitch]]` | Moves over the middle of ADT tile x_y, drops onto the ground once it loads, lifted by `above` yards (default 150), facing north at `pitch` (default -60). |
  | `camGround [above]` | Drops the camera onto the ground below (default 2 yards above). |
  | `camSpeed yards` | Sets the movement speed. |
  | `pathingState [n]` | The destructible building state the Pathing view draws: 0 intact (default), 1–3 the alternative models, -1 all. |
  | `pathingGraph [0\|1]` | The Pathing view's MSCN path graph on or off. |
  | `pathingCull [0\|1]` | The Pathing view's frustum test (on by default); off draws every part within the far clip, to compare. |
  | `viewToggle <label> [0\|1]` | Sets a View > Display toggle by its label, e.g. `viewToggle Pathing 1`; no value flips it, no label lists them. |

  **Command file:** a few times a second the editor runs each line of `WowEditCommands.txt` (next to the exe) as a console command, deletes the file and rewrites `WowEditCamera.txt`, so a script can place the camera and switch views without keyboard or mouse input. View > Display > Camera Position shows the same state on the view.
- **Pathing (PM4):** View > Display > Pathing draws the server navigation data of the tiles around the camera (`docs/PM4.md`).
- **Render distance:** View > Render Distance shows a bar with sliders for the view distance (`farclip`, 183 to 1583 yards, default 1583; the editor sets `farClipOverride 1` so the old world maps get the full range too), the doodad and WMO distance (`environmentDetail`, 0.5 to 1.5, default 1.5), ground clutter (`groundEffectDist`, 0 to 140 yards, default 70) and the WDL horizon (`horizonFarclipScale`, 3 to 6, only with fog). The view distance is also how far the world loads: `World::PrepareAreaOfInterest` loads tiles and chunks 1.25 to 2 times the far clip around the camera. They are saved in WowEdit.ini at exit.
- **Cursor and focus:** the Windows arrow over the 3D view (the view subclasses the device window for `WM_SETCURSOR`, which the D3D window procedure otherwise answers with the game's hardware cursor). Clicking the 3D view gives it the keyboard; its focus changes reach the engine as `WM_ACTIVATE`, so keys held when a control bar takes the focus are released. A click on a slider bar gives the keyboard back to the view; toolbar buttons never take it.
- **Tools:** the tools toolbar's modes are one at a time: picking one up puts the others down, and Esc or the red button at the top puts the current one down. Terrain > Terrain Tools (Ctrl+B, the landscape button) shows the brush preview and brings out the Terrain window: the brush modes (kept for the terrain edits to come; the brush only previews) and the strength, size (radius, in yards) and falloff (inner circle) sliders. Closing the window puts the terrain tools down. **World > Area List** (the coloured map button) enables single-chunk area painting and the Area IDs overlay. Ctrl-click terrain to sample its area, then click other chunks to apply it. Use Ctrl+Z or Ctrl+Y to undo or redo. **Project > Save Area Edits** (Ctrl+S) saves a map-specific file next to WowEdit.ini, and reopening the map reloads those overrides. Opening another map or closing the editor asks to save unsaved edits. They affect the editor's area display and leave the original ADTs intact.

## Lua functions (`WoW/Source/Ui/GameUI_Scripts.cpp`, DEBUG)

In the release build, these functions are bound to the shared return-0 stub.

| Function | Status | Notes |
|---|---|---|
| `TogglePlayerBounds()` | works | Toggles the bounding sphere on the player model. |
| `ToggleTris()` | no-op | Already a return-0 stub in 0.5.3. |
| `TogglePortals()` | no-op | Already a return-0 stub in 0.5.3. |
| `ToggleCollision()` | no-op | Already a return-0 stub in 0.5.3. |
| `ToggleCollisionDisplay()` | no-op | Already a return-0 stub in 0.5.3. |
| `GetDebugStats()` | stub | |
| `TogglePerformanceDisplay()`, `TogglePerformanceValues()`, `TogglePerformancePause()`, `ResetPerformanceValues()` | stub | |
| `GetExtendedItemInfo()` | stub | Debug-only status is inferred from its name; there is no 0.5.3 reference. |

## 0.8 / 0.9.1 debug features not ported

- `showfootprints`: already a retail 3.3.5 CVar (`CWorldParam::ShowFootprintsCallback`).
- The movement speed and turn rate cheats (0.9.1 `CGUnit_C::OnAllSpeedChangeCheat` / `OnTurnRateChangeCheat`):
  they read the speed from the gamepad axes and send server cheat opcodes, so they need server support.
- The collision toggle (`CMovement::ToggleCollision`): a pending move action the server sends.
