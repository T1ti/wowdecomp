# Debug and developer commands

This page lists the console commands, CVars and Lua functions that only exist when the client is built with
`WOWDECOMP_DEBUG_FEATURES` or `WOWDECOMP_TOOL_FEATURES`. They come from debug code that was stripped from the 3.3.5
retail build. Most were recovered from 0.5.3, where the code was still compiled in.

Retail console commands (`port`, `worldport`, `perf` and the like) are not listed here. They are always compiled.

Status values:

- **works**: implemented.
- **no-op**: implemented, but does nothing on purpose (same as 0.5.3).
- **stub**: registered, but the handler is still a TODO.
- **untested**: implemented and compiled, not tried in the game yet.
- **flag only**: sets a world flag that nothing reads yet.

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
| `reloadShaders` | works | Port addition: reads the shaders in use again from their BLS files, to see an edited shader without starting again ([Shaders.md](Shaders.md)). Direct3D 9 only. A shader that cannot be read or that the device refuses keeps its old code, and is named. |
| `resxy`, `resmode`, `bitdepth`, `3dapi` | no-op | Empty in 0.5.3 too. |
| `showbounds [box]` | works | Toggles the bounding sphere, or the box with `box`, on the tracked object's model, or on the player's model if nothing is tracked. Uses the Gxu debug-draw module. |
| `showhittest` | works | Toggles the geometry object picking tests (half transparent red) on the tracked object's model, or on the player's model if nothing is tracked. From 0.8 and 0.9.1, which registered it (0.5.3 did not). Their models had separate hit-test shapes; the M2 format has none, and 3.3.5 picks an object by its model's skinned render triangles (skipping batches flagged not to be hit-tested), so that is what it shows. The collision mesh has its own display (`showCollision`). |
| `showunselectable [red green blue]` | untested | Draws the geometry cursor picking skips (M2 batches flagged no-hit-test) on the tracked object's model, or the player's, half transparent, in yellow or the given color (0..255 each); again with no color turns it off. 0.5.3 recolored such geosets in `ModelShowUnselectable`, which nothing called; the command name is the port's. |
| `dloc`, `dfacing` | untested | Print the player's position and facing, as the client knows them. |
| `loc`, `facing` | untested | Ask the server for the player's position or facing (`CMSG_QUERY_OBJECT_POSITION` / `ROTATION`) and print the answer. The server has to support it. |
| `tloc` | untested | Prints the locked target's position, facing and distance, then asks the server for both. |
| `cameraClip [0\|1]` | untested | Turns the camera's collision with the world off or on. |
| `drawlog`, `animlog` | no-op | Only print that the log is stopped: the logs were already compiled out of 0.5.3 and 0.9.1. |
| `motionBlend` | untested | Turns the blending between two animations off or on, for the model under the cursor, or the player's. |
| `forceanim <name> [variation]`, `resetanim` | untested | Plays an animation on the locked target (`stand`, `death`, `walk`, `run`, `attackunarmed`, `wound`, `attackunarmedcrit`, `woundcrit`), or gives it back its own. The unit's next animation replaces a forced one. |
| `dirwtf` | untested | Prints the names listed in `wtfdir.txt`. |
| `mem` | stub | Listed Storm's heaps; the 3.3.5 Storm uses the system's. |
| `debugTargetInfo` (CVar) | untested | Adds class, health and power to the tooltips of creatures, the debug status to those of game objects, and the AI state if the server answers `CMSG_DEBUG_AISTATE`. |
| `showGUIDs` (CVar) | untested | Adds the GUID to unit and game object tooltips. |
| `ErrorFileLog` (CVar) | stub | Needs the system message log file, which 3.3.5 emptied. |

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
| `enumTextures <name>`, `enumTextureGxCache <name>` | untested | Write `Logs\<name>_<time>.log`: every texture loaded from a file with its format, size and flags, and the totals by kind; or the textures kept for reuse. In the 0.9.1 format, without its terrain total. |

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
| `CombatDebugForceActionOn` / `Off <0-17>` | untested | Ask the server to force a combat result for the player (always crit, always miss...). Without a number, lists them. 0.5.3 message. |
| `CombatDebugForceActionOtherOn` / `Off <0-17>` | untested | The same for the victim. |
| `CombatDebugShowFlags` | untested | Prints the flags the server sends back. |
| `DumpDeathHoldLogs` | stub | 3.3.5 units have no death holds. |
| `playercombatlogdebug <0\|1>` | untested | Prints the rolls behind proc resists, spell misses and spell damage, and writes them to `PlayerCombatLog.txt`, when the server adds them to its combat messages. Only part of the 0.9.1 log. |
| `showEffectsStandalone` (CVar) | stub | |
| `animDebug` | works | Makes the locked target the anim debug target (no target: off), from 0.8. Every animation its model starts is printed to the console, with the 0.8 wording: `**** <time> "<unit>" "<anim>" playing [on bone "<key bone>"]`, with the 0.8 key bone names (the wheel bones, which 0.8 lacked, are named after the 3.3.5 enum). When the model lacks the animation, a `doesn't have "<anim>", falling back to "<anim>"` line comes first. The command name is the port's; 0.8 had the setter without a command. Its queueing and interrupting lines are not ported, because they came from the 0.8 unit animation queue, which 3.3.5 does not have. |

## Sound (`WoW/Source/SoundInterface/SndDebug.cpp`, DEBUG)

| Command | Status |
|---|---|
| `SndDebugPingSound <sound id> <ms>` | untested: plays a SoundEntries sound where the player stood, again and again; 0 stops it |
| `SndDebugRoomType <0-25>` | untested: the reverb of an FMOD environment; without a number, the zone's again |
| `env <id>` | untested: the reverb of a SoundProviderPreferences record, until `env -1` |
| `envlist` | untested: lists those records |

## UI (DEBUG)

| Command | File | Status |
|---|---|---|
| `PLightInfo <0\|1>` | `UIUtil/PortraitButton_Debug.cpp` | untested. Prints one of the two portrait lights. |
| `PLightEnable`, `PLightOmni <light> <0\|1>`; `PLightAmbIntens`, `PLightDirIntens <light> <value>`; `PLightAmbColor`, `PLightDirColor <light> <r g b>`; `PLightDirPos <light> <x y z>` | `UIUtil/PortraitButton_Debug.cpp` | untested. Change them, for the portraits drawn from then on. They start at the 3.3.5 lighting. |
| `showsmartrects` (CVar) | `UIUtil/SmartScreenRect_Debug.cpp` | untested. Outlines the screen rectangles of nameplates (green) and world text (yellow). The drawing is the port's: nothing in 0.5.3 read the CVar. |
| `SeeIfWorldFrameSucks` | `Ui/WorldFrame_Debug.cpp` | untested. Lists the models still fading out and removes them. |

## Tool build (`WOWDECOMP_TOOL_FEATURES`)

| Command | File | Status | Notes |
|---|---|---|---|
| `debugDrawTest` | `Ui/WorldFrame_DebugDrawTest.cpp` | works | Toggles a test scene in front of the player that exercises the Gxu debug-draw module: every shape and style, sphere LODs, lines, an oriented box, a texture and text. |

## World editor (`WowEdit/`, tool build)

The standalone editor uses 8.1 terrain overlay and brush shaders rewritten for Shader Model 3. They are built with the editor into `WowEditData` beside the exe, which has to go along when the exe is copied elsewhere, and need a Direct3D 9 or 9Ex device ([Shaders.md](Shaders.md), "The editor's shaders"). The editor console says when one cannot be loaded; Project > Reload Shaders (console: `reloadShaders`) reads them, and the client's, again.

The tool build makes `WowEdit64.exe`, an MFC application (`Tools/WowEditApp`, MFC in a shared DLL, so Visual Studio needs the "C++ MFC for latest build tools" component) around the editor core in `WowEdit/` (`WowEdit/Source/App/WowEditEngine.h`). It is a single-document application: the document is the open map, the view holds the engine's 3D window, and the frame is laid out as Blizzard's WoWEdit: the menu bar (Project, Edit, View, Terrain, World, Spawning, State Control, Text, Spells, Items, Misc, Help), three docked toolbars (main along the top, tools down the left, display toggles along the bottom), and the status bar with the frame rate. The toolbar icons come from Kaev/WoWEdit.GUI (`Tools/WowEditApp/res/README.md`); WoWEdit's buttons the editor does not have yet are shown disabled. The engine keeps the main loop and shares the client's archive, graphics, and world services: its device window is a child of the view (`GxSetHostWindow`), and its message pump runs MFC's message translation (`OsGuiSetMessageFilter`) and idle updates. It renders the world around a free camera.

- **Settings:** `WowEdit.ini` next to the exe, written with defaults on the first run. `DataPath` is the game's `Data` folder (or the folder holding it; empty means the exe's folder). `MapId` and `StartX/Y/Z` set the map and camera position at start, and are saved on exit. The editor keeps its own cvars in `WTF\WowEdit.wtf` in the game folder (always windowed), apart from the game's `Config.wtf`. The window placement and the control bar layout are also kept in WowEdit.ini.
- **Camera:** hold the right mouse button and move the mouse to look (the cursor stays visible and free, and the view turns at its pace), W/A/S/D (or the arrow keys) to move, E/Q up and down, Shift for four times the speed, mouse wheel to change the speed. With View > AZERTY Movement Keys (or `Keyboard=AZERTY` in WowEdit.ini; empty detects the layout) the keys are Z/Q/S/D, E up and A down.
- **Maps:** the document is the project, the 3.3.5 data ("World of Warcraft Editor - Data 3.3.5"). Project > World Tool (Ctrl+O, the globe at the left of the main toolbar) shows the World window: Map.dbc's maps, the one open selected; Open or a double click opens another. Map 0 starts at Northshire; other maps start over the middle of their terrain, dropped onto the ground once it loads.
- **View:** View > Display and the display toolbar along the bottom hold toggles named after WoWEdit's bottom toolbar (wowdev.wiki/WoWEdit): Game View (match in-game view), Grid, Area IDs, Impassable, Terrain, Shadows, Fog, Doodads, Detail Doodads, WMOs, Water, Sky, Particulates, Wireframe, Normals, Collision and Markers. Grid draws chunk and tile lines. Wireframe adds cells and diagonals over the textured ground. Area IDs colors terrain chunks by area and labels the area under the cursor. Collision (WoWEdit's since 2014) draws the WMO groups as all the faces that collide in them, the invisible collision included, white with blue edges, in place of the textured WMOs, so the WMOs toggle hides it too. Markers draws sample spawn points and paths near the editor camera. Fog starts off; on, it ends at the game's view distance for the graphics quality (Ultra: 1277 yards, less on the old world maps), whatever the editor's own view distance. The WDL horizon goes with it (without fog it is a flat white band). View > Time of Day and the clock drop-down on the main toolbar set the time of day (dawn, noon, dusk, midnight).
- **Camera commands** (`WowEdit/Source/App/WowEditCameraTools.h`, port addition, so that agents and scripts can drive the view):

  | Command | Notes |
  |---|---|
  | `camPos` | Prints the camera (map, position, yaw/pitch in degrees, ADT tile and chunk, PM4 grid cell) and writes it to `WowEditCamera.txt` next to the exe. |
  | `camGoto x y z [yaw [pitch]]` | Moves the camera; yaw counterclockwise from +X (north), pitch up from the horizon, degrees. |
  | `camFace yaw pitch` | Turns the camera. |
  | `camFov [degrees]` | Sets the vertical field of view until the editor closes: 60 is the default, WoWEdit's (measured on a 1.9.0 and a 4.0.0 screenshot); 54 is the game's. Game View does not change it. |
  | `camTile x y [above [pitch]]` | Moves over the middle of ADT tile x_y, drops onto the ground once it loads, lifted by `above` yards (default 150), facing north at `pitch` (default -60). |
  | `camGround [above]` | Drops the camera onto the ground below (default 2 yards above). |
  | `camSpeed yards` | Sets the movement speed. |
  | `pathingState [n]` | The destructible building state the Pathing view draws: 0 intact (default), 1 damaged, 2 destroyed, 3 rebuilding, -1 all. |
  | `pathingGraph [0\|1]` | The Pathing view's MSCN path graph on or off. |
  | `pathingCull [0\|1]` | The Pathing view's frustum test (on by default); off draws every part within the far clip, to compare. |
  | `pathingClassic [0\|1]` | The Pathing view as WoWEdit 1.9.0 drew it (the Display bar's button, on by default), or with a color for each layer (the Pathing Tool's). |
  | `viewToggle <label> [0\|1]` | Sets a View > Display toggle by its label, e.g. `viewToggle Pathing 1`; no value flips it, no label lists them. |
  | `openMap <ID \| folder>` | Opens a map by its Map.dbc ID or its folder under `World\Maps`. Refused while there are unsaved edits. |
  | `saveEdits`, `discardEdits` | Saves or drops the map's unsaved edits. |
  | `wait [seconds]` | In the command file only: waits that long, or without a number until the view has loaded. |
  | `closeEditor` | Closes the editor. Refused while there are unsaved edits. |

  **Command file:** a few times a second the editor takes `WowEditCommands.txt` (next to the exe), deletes it and runs its lines as console commands, one after another, each once the one before is done (a map opened, `renderMinimap` finished, `wait` over). A line that fails to open a map or to save drops the rest; a file starting with the line `stop` drops what is still waiting and ends a minimap render. `WowEditCamera.txt` goes away when a file is taken and comes back when its lines are done: `ok` or `failed: <line>`, then the camera. So a script can work through several maps without keyboard or mouse input (`WowEdit/Source/App/WowEditCommandFile.h`). View > Display > Camera Position shows the same state on the view.
- **Pathing (PM4):** View > Display > Pathing draws the server navigation data of the tiles around the camera (`docs/PM4.md`).
- **Render distance:** View > Render Distance shows a bar with sliders for the view distance (`farclip`, 183 to 1583 yards, default 1583; the editor sets `farClipOverride 1` so the old world maps get the full range too), the doodad and WMO distance (`environmentDetail`, 0.5 to 1.5, default 1.5), ground clutter (`groundEffectDist`, 0 to 140 yards, default 70) and the WDL horizon (`horizonFarclipScale`, 3 to 6, only with fog). The view distance is also how far the world loads: `World::PrepareAreaOfInterest` loads tiles and chunks 1.25 to 2 times the far clip around the camera. They are saved in WowEdit.ini at exit.
- **Cursor and focus:** the Windows arrow over the 3D view (the view subclasses the device window for `WM_SETCURSOR`, which the D3D window procedure otherwise answers with the game's hardware cursor). Clicking the 3D view gives it the keyboard; its focus changes reach the engine as `WM_ACTIVATE`, so keys held when a control bar takes the focus are released. A click on a slider bar gives the keyboard back to the view; toolbar buttons never take it.
- **Tools:** the tools toolbar's modes are one at a time: picking one up puts the others down, and Esc or the red button at the top puts the current one down. Terrain > Terrain Tools (Ctrl+B, the landscape button) shows the brush preview and brings out the Terrain window: the brush modes (kept for the terrain edits to come; the brush only previews) and the strength, size (radius, in yards) and falloff (inner circle) sliders. Closing the window puts the terrain tools down. **World > Area List** (the coloured map button) enables single-chunk area painting and the Area IDs overlay. Ctrl-click terrain to sample its area, then click other chunks to apply it. Use Ctrl+Z or Ctrl+Y to undo or redo. **Project > Save Area Edits** (Ctrl+S) saves a map-specific file next to WowEdit.ini, and reopening the map reloads those overrides. Opening another map or closing the editor asks to save unsaved edits. They affect the editor's area display and leave the original ADTs intact.

## Developer and GM commands (`WoW/Source/ClientCommands_Debug.cpp`, DEBUG)

The commands 0.5.3 registered and 3.3.5 dropped, registered in the game only. All are untested. Most only send a
request, and the server decides: the opcodes are the 3.3.5 ones, but the payload is 0.5.3's, and what a 3.3.5 server
expects is unverified.

| Command | Notes |
|---|---|
| `ci`, `cm`, `cgo`, `pet <id>` | Create an item, a monster, a game object or a pet. |
| `dm`, `targetattack <guid>` | Destroy the targeted monster, or make it attack a unit. |
| `speed`, `walkspeed`, `swimspeed`, `turnspeed <value>` | Change the mover's speed at once and tell the server. |
| `money <copper>`, `level`, `petlevel <n>`, `recharge`, `save`, `deathbind` | Change or save the character. |
| `learn <spell>`, `setskill <level> <name>`, `useskill <spell> <count>`, `cooldown`, `cooldownPet`, `setfaction <level> <name>` | Spells, skills, cooldowns and reputation. |
| `clearquest`, `flagquest`, `finishquest <id>` | Quests. |
| `TaxiClearAllNodes`, `TaxiEnableAllNodes`, `TaxiShowNodes` | Flight points. |
| `godmode <0\|1>`, `beastmaster [off]`, `undressme`, `cinematic <id>`, `bootme`, `db <name>`, `sendevent <id>`, `ChangeCellZone <id>` | Other requests. |
| `time`, `gametime <hh:mm>`, `gamespeed <n>`, `spawntime <hh:mm>` | The server's clock. |
| `friends` | Asks for the friend list (3.3.5 payload). |
| `dtime`, `localtime <hh:mm>` | Print or shift the client's time of day only. |
| `TerminalVelocity [m/s]`, `cameratarget`, `scaleui <scale>`, `zoneintroreset` | Client only: fall speed limit, camera on the target, interface scale, zone intro music. |
| `invis [off]`, `bindplayer [name]`, `summon <name>`, `showlabel <0\|1>`, `setsecurity <name> <group>`, `nuke <name>` | GM commands. |

Not restored: what the interface or slash commands do now (trade, group, guild, vendors, stables), `attackme`, `levelup`
and `rwhois` (their opcodes are gone), `ghost` and `mixer` (their systems are), and `new`, `append`, `end`.

## Debug log (DEBUG)

The client's `DebugLog` calls, which the release compiled out, write to the debugger. Set the environment variable
`WOWDECOMP_DEBUGLOG` to `1` to write them to `Logs\debug.log` too, or to the path of another file (port addition).

## Freeze watchdog (DEBUG)

`Engine/Source/Storm/Source/SErrWatchdog.inl`, from 0.5.3 (3.3.5 still calls it, emptied). When the game's main loop
has not run for 20 seconds, or on Ctrl-Alt-Shift-PageDown, it writes the stack of every Storm thread to a file in
`Errors`. Untested.

## Lua functions (`WoW/Source/Ui/GameUI_Scripts.cpp`, DEBUG)

In the release build, these functions are bound to the shared return-0 stub.

| Function | Status | Notes |
|---|---|---|
| `TogglePlayerBounds()` | works | Toggles the bounding sphere on the player model. |
| `ToggleTris()` | no-op | Already a return-0 stub in 0.5.3. |
| `TogglePortals()` | no-op | Already a return-0 stub in 0.5.3. |
| `ToggleCollision()` | no-op | Already a return-0 stub in 0.5.3. |
| `ToggleCollisionDisplay()` | no-op | Already a return-0 stub in 0.5.3. |
| `GetDebugStats()` | untested | Game time, position, facing, WMO group, map object counts (in use, free) and day progression, for FrameXML's `ToggleStats()`. |
| `debuginfo(...)` | untested | Writes the calling script, its locals and the arguments to the debugger. |
| `TogglePerformanceDisplay()`, `TogglePerformanceValues()`, `TogglePerformancePause()`, `ResetPerformanceValues()` | stub | |
| `GetExtendedItemInfo()` | stub | Debug-only status is inferred from its name; there is no 0.5.3 reference. |

## Loose files (DEBUG, and always in the world editor)

A development client and `WowEdit64.exe` call `SFile::EnableDirectAccess(SFILE_ACCESS_DISK)`, so a file in the game
folder or its `Data` folder, at the same relative path as in the archives, is read instead of the archived one. The
release client passes `SFILE_ACCESS_ARCHIVES`, as the 3.3.5 binary does. In tool builds a file in the editor's project
folder wins over a loose one. The file list is built once, on the first
lookup that uses it, so files added later need a restart. Changed interface files still have to pass the signature
checks unless the build has `WOWDECOMP_DISABLE_SIGNATURE_CHECKS`.

## 0.8 / 0.9.1 debug features not ported

- `showfootprints`: already a retail 3.3.5 CVar (`CWorldParam::ShowFootprintsCallback`).
- The movement speed and turn rate cheats (0.9.1 `CGUnit_C::OnAllSpeedChangeCheat` / `OnTurnRateChangeCheat`):
  they read the speed from the gamepad axes and send server cheat opcodes, so they need server support.
- The collision toggle (`CMovement::ToggleCollision`): a pending move action the server sends.
