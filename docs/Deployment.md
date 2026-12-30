# Archives, signatures and patches

The tools that turn changed data into something the client loads. They are built with the project
(`WOWDECOMP_DEPLOY_TOOLS`, on by default on Windows) into `bin/Win`. The client does not depend on them.

| | | |
|---|---|---|
| `MakePatch` | `WoW/Tools/MakePatch` | a directory of files to a finished patch archive: the one to use day to day |
| `mopaq` | `Tools/MoPaq` | makes, changes, lists and extracts MPQ archives |
| `Signature` | `Engine/Tools/Signature` | makes keys, signs and verifies files |
| `Blip` | `Engine/Tools/Blip` | writes BLP textures again, in another format or with new mipmaps |

## Making a patch

Put the changed files in a directory, named as the client names them:

```
mypatch/DBFilesClient/Map.dbc
mypatch/World/Maps/Azeroth/Azeroth_32_48.adt
mypatch/textures/Minimap/Azeroth/map32_48.blp
```

```
MakePatch mypatch "<game>/Data/patch-4.MPQ" -g "<game>/Data"
```

The name decides the order: the client looks in `patch-4.MPQ` before `patch-3.MPQ`, Blizzard's last. `-d <file>` takes a
list of files to delete from the game, and `-w <directory>` writes the result to a directory instead, to look at.

In WowEdit, `Project > Export Patch` does the same with the project's folder.

Files that editors leave in the directory and the client does not read are left out, and counted: `.json`, `.pm4`,
`.pd4`, `.pathlog`, `.mpq`, `.psd`, `.noggitproj` and the like (`GameFiles.cpp`, `IsWorkFile`). With `-s` nothing is.

This is enough for any client as long as the patch does not change the interface (`Interface/GlueXML`,
`Interface/FrameXML`). For that, the client needs its own keys, or to be built with `WOWDECOMP_DISABLE_SIGNATURE_CHECKS`.

### Minimaps

The client finds a minimap tile through `textures\Minimap\md5translate.trs`, which gives the file its name: the MD5 of
the `.blp` file, plain and in lower case. Tiles in a patch directory keep the readable name, as above; `MakePatch`
renames them and updates the list.

WowEdit renders them: see [The minimap's tiles](#the-minimaps-tiles).

### NPC textures

A humanoid NPC has its skin and clothes in one texture, `textures\BakedNpcTextures\<name>`, that its record in
CreatureDisplayInfoExtra names (`BakeName`). The client composes a player's while it runs, but never an NPC's: a new
record without its texture gives an NPC without a skin. `MakePatch` warns of those a patch lacks.

`Project > Bake NPC Textures` in WowEdit makes the missing ones, with the client's own code for players, as Blizzard's:
256x256, DXT1. The console's `bakeNpc <ID>` makes one record's again after a change.

They are not renamed, unlike the minimap's tiles. `CreatureDisplayExtra-<ID>.blp` is the name Blizzard ended up with, and
the one to give new records. The older names are 128 bits in hexadecimal, some a digit or more short, as numbers printed
without their leading zeros are. They are not the MD5 of the file, of a part of it, or of the record's numbers: probably
of the image it was made from. Baked again from their records, 150 of Blizzard's differ by about 2 % on average; the
older ones are all a little brighter than their own skins and clothes, the newer ones mostly not.

## What goes in which patch

Blizzard's archives say what they were made for, in `component.wow-data.txt`:

| | Build | |
|---|---|---|
| `common`, `expansion`, `lichking` | | the three games, as repacked for 3.0 |
| `patch.MPQ` | 10179 | 3.2.0, and all of 3.0 and 3.1 before it |
| `patch-2.MPQ` | 10958 | 3.3.0 |
| `patch-3.MPQ` | 12340 | 3.3.5, and the ones between |

The `patch-<locale>` archives go with them, and have the interface and the data tables. So a patch collects the changes
since the last archive that was closed, and small updates are folded into the open one.

A WowEdit project is that open archive: every export makes the archive anew from the whole project. To start the next
one, keep the archive in the game's Data folder, and point Project Settings to a new, empty project folder: its export
gets the next number. One project for each archive also keeps what changed for which release apart.

## A client with its own keys

The client has Blizzard's public keys built in, so nobody else can sign for it. A client of your own gets your keys:

1. `Signature MakeClientKeys <keys>`, once. Keep the directory out of the repository, and the two `.key` files to
   yourself: who has them can sign for your client. Running it again keeps the keys that are there.
2. Configure the client with `-DWOWDECOMP_SIGNING_KEYS=<keys>` and build it.
3. Make each patch with `-k <keys>`.

A client like that does not start with Blizzard's data alone, which is signed with other keys: it needs a patch made
with `-k`, even one of an empty directory. There can be several; the one the client looks in first must be the last one
made, as its `signaturefile` counts.

Without the option the client is the original one.

### What the client checks

| | Key | Signed as | When it is wrong |
|---|---|---|---|
| `signaturefile`: a list of files and their MD5 | data | no name | the client does not start |
| `Interface\GlueXML\GlueXML.toc.sig`, `Interface\FrameXML\FrameXML.toc.sig`: the MD5 of all the files the `.toc` leads to | interface | `GLUEXML.TOC.SIG`, `FRAMEXML.TOC.SIG` | "interface files are corrupt" |
| `Interface\AddOns\X\X.toc.sig`, checked with the `X.pub` next to it | interface | `X.TOC.SIG` | the addon is not secure |
| `wow-patch.mpq`, the patch a server sends | data | `ARCHIVE` | it is not run |
| Programs a server sends (`Scan.dll`) | data | no name | they are not run |

The MD5s in `signaturefile` are not used: 3.3.5a reads them, but opens its archives in a way that never compares them.
`MakePatch` keeps them right all the same. The survey archive and Warden's modules have keys of their own, which stay
Blizzard's.

A signature is `NGIS` and 256 bytes after the data: RSA-2048 over a SHA-1 of the data and the name.

## mopaq

`mopaq -?` lists the options. The usual ones:

```
mopaq -R out.MPQ mypatch\*          a new archive, with names relative to mypatch
mopaq -a -r out.MPQ World\a.wmo     adds or replaces a file, with the name as given
mopaq -T out.MPQ                    lists the files
mopaq -Xdir out.MPQ                 extracts them to dir
mopaq -d out.MPQ World\a.wmo        removes a file
mopaq -t out.MPQ                    gives the space of removed files back
mopaq -s<keys>\data.key ...         signs the archive, as wow-patch.mpq needs it
```

An archive holds at most 4 GB. Changing one in place writes over its tables: work on a copy of one that matters.

## Blip

```
Blip -d 5 -8 -o out textures\*.blp    DXT5 with 8 bits of alpha
Blip -s -o out mydata\*.blp           the same formats with new mipmaps, subdirectories too
```

Without options a texture keeps its format and alpha. The input is BLP, not TGA as Blizzard's was. Each pass through DXT
loses some of the image, so it never writes over its source.

| | Written as | Used for |
|---|---|---|
| `-d 1` | DXT1; `-1` for 1 bit of alpha | world and dungeon textures, minimaps, baked NPCs |
| `-d 3`, `-d 5` | DXT3, DXT5 | textures with soft alpha; later data has mostly DXT5 |
| `-d 0` | 256 colors, 0, 1, 4 or 8 bits of alpha | `Character` and `Item\TextureComponents`: the client composes them, and only takes this format |

## The horizon terrain (.wdl)

`World\Maps\X\X.wdl` is the coarse terrain the client draws beyond the loaded tiles. It is made from the ADTs. WowEdit
updates the tiles it saves in it when their heights or holes changed. **Project > Rebuild Low Detail Terrain** (console:
`rebuildLowDetail`) makes the open map's again from all its tiles: after another tool changed them, or when a WMO was
removed.

Blizzard's tool for it is not known. The rules come from comparing its files with its ADTs:

- the outer 17x17 heights are the chunks' corners
- the inner 16x16 heights are the mean of each chunk's first 8x8 outer heights
- both are whole yards, the fraction cut off towards zero
- a chunk is a hole only when all 16 of its hole bits are set
- a WMO is listed when it has a low detail version beside it, `<name>_low.wmo`, with the placement the ADT has. To give
  a building one, make that file and save or rebuild

Rebuilt from the game's own ADTs, the files of Azeroth, Kalimdor and Icecrown Citadel are Blizzard's byte for byte.
Northrend's and the Isle of Conquest's have the same content, with the WMOs in another order. Outland's has one height of
436,000 that is 1 yard off, a rounding of a mean of -220.9999.

## The world map's zones (.zmp)

`Interface\WorldMap\X.zmp` tells the client which zone of a continent is under the cursor on the world map. It is
128x128 area IDs over the whole map: a cell for 8x8 chunks, with the area ID of its first (north-west) chunk. So an area
that has none of those chunks is not on it.

WowEdit updates the cells of the tiles it saves when their area IDs changed. **Project > Rebuild World Map Zones**
(console: `rebuildZoneMap`) makes the open continent's again from all its tiles, after another tool changed them. A map
is a continent when `WorldMapArea.dbc` has a record for it without an area.

Blizzard's tool for it is not known, and some cells were set by hand after it. The zones of the blood elves and the
draenei are on the Expansion01 map, but the world map shows them on Azeroth and Kalimdor: their cells there are blocks
of whole tiles around the picture. Ironforge, the Undercity and a few more are in too. WowEdit leaves such cells as they
are:

- saving changes a cell only when it had the area its chunk had before
- a rebuild keeps a cell when no chunk of the map has its area

To set cells by hand, edit the file: rows from north to south, 32-bit area IDs.

Rebuilt from the game's own ADTs, the files of Kalimdor, Outland and Northrend are Blizzard's byte for byte. Azeroth's
has 7 cells of 16,384 that are not: set by hand to the Eastern Plaguelands, which the terrain has elsewhere.

The game has these files in the `patch-<locale>` archives, but a `patch-4.MPQ` counts before those. (Not for the
languages whose name sorts after "patch", `ruRU`, `zhCN` and `zhTW`: there the patch must be a `patch-<locale>-4.MPQ`.)

## The minimap's tiles

`textures\Minimap\<map>\map<x>_<y>.blp` is a map tile from above. Blizzard's tool for them was Mapstitcher, by Tim
Truesdale (The WoW Diary, John Staats); nothing of it is known but its name and that it rendered the world from above.

In WowEdit, `Project > Render Minimap` renders the tile under the camera, those with an ADT in the project, or the whole
map, into the project's folder. The view shows each tile as it renders, with edits not saved yet; Esc stops. The view must
be at least 256x256 pixels. In the console: `renderMinimap [tile | project | map | x y]`. Saving does not render them.

How the tiles look is measured: rendered from the game's own files and compared with Blizzard's.

- 256x256, DXT1 without mips, straight down, north up. Black where there is nothing.
- One gray light for every place, 128 ambient and 200 diffuse, from where the game's sun is at noon. No shadows or fog.
- The terrain has no holes.
- M2 models with a bounding radius of 6.25 yards or more, 3 pixels, are in: 29 % of those just under it were, and 85 %
  of those just over it. Trees and bushes are not, whatever their size.
- WMO groups with the flag 0x80, out of the players' reach, are not: three treetops in Darnassus, two groups in
  Stormwind.
- WMOs with an interior that hang in the air are not: Dalaran, with the four rocks that are groups of the same WMO, and
  the necropolises. WowEdit takes 48 yards over the ground (the `.wdl`'s heights) and over the sea; Blizzard's lowest
  one left out is at 63, and the highest building that is in at 32. What floats without an interior is in, such as the
  platforms of the Nexus. That this was Blizzard's rule is a guess, but it fits all that was found. A map without a
  `.wdl` has them all in.
- The light in the vertex colors (`MOCV`) of a WMO's exterior groups is left out if its header has the flag 8, with which
  the client uses the colors as they are in the file. Without the flag it is in. It made Wyrmrest Temple and Icecrown
  Citadel look icy. Why Blizzard's tool did so is not known.
- WMOs do not reflect their environment textures.
- The terrain has its specular highlights, in the color of the map's default sun at noon, but not on the maps of The
  Burning Crusade, Outland and its dungeons. Azeroth and Kalimdor are mixed: more tiles are closer with them, mostly the
  ones that differ most, but some deserts are not.
- Terrain without a texture is white.
- Models are at the first frame of their animations, so a tile comes out the same whenever it is made. Blizzard's were at
  any moment.
- The map's water has Light.dbc's colors at noon without light or waves, from the shallow to the deep one with the depth
  byte in the ADT. Rivers have the opacity of oceans, 75 % to 100 %, unlike in the game. It is
  the light at each place, but on the maps of The Burning Crusade the map's default one.
- A WMO's water has the flat color of its liquid material (`diffColor` in `MOMT`), at 75 %.

Later versions of the game have a color for this in LiquidType.dbc, `MinimapStaticCol`. In 3.3.5 that file's color columns
are all 0, and the later colors do not match these tiles.

All 3,606 tiles of the four continents, rendered so and compared (levels of 255, on average over a tile's pixels):

| | Tiles compared | Median tile | 5 or less | 10 or less |
|---|---|---|---|---|
| Azeroth | 687 | 3.7 | 62 % | 99 % |
| Kalimdor | 979 | 4.1 | 54 % | 96 % |
| Outland | 800 | 0.7 | 83 % | 96 % |
| Northrend | 1,131 | 0.7 | 79 % | 93 % |

The other maps with terrain, 62 dungeons, battlegrounds and tests, render the same way. Blizzard has 1,622 tiles of 53 of
them: 45 % are at 5 or less and 66 % at 10 or less. Most of the rest are Blizzard's from other days: lit by the light of
the place (Alterac Valley, the Culling of Stratholme, Magisters' Terrace), of an older version of the map (Warsong Gulch,
the Deadmines, the Emerald Dream), or one dark red (the Scarlet Monastery, Razorfen Downs, around the Icecrown dungeons).

`ExteriorTest`, a test map, has two chunks in tile 32, 25 whose compressed alpha maps run over the end of a row. The
client writes them past its row buffer (`CMapRenderChunk::DecodeAlphaRLE`), and all terrain that loads later has stripes,
until it is started again. None of the other maps rendered do this.

What still differs:

- Blizzard's tiles are of many dates, and show places as they were: water where the ADT has none now, and the other way
  around.
- A few tiles around Silvermoon are orange in Blizzard's. They have the colors of Outland's default light in Light.dbc
  in place of the gray one. The tiles next to them do not, so it is probably an oversight.
- Snow is brighter in Blizzard's, often plain white, in Dun Morogh, Winterspring and the Storm Peaks.
- The middle of Icecrown Citadel is not the same: Blizzard's looks like an earlier version of the WMO.
- The domes of the Netherstorm are at other moments of their animation, and not all at the same one.
- Whether a model is a tree goes by its file's name here. Blizzard's rule is not known: a few mushroom trees and shrubs
  are in, and a few large models are not.

The insides of buildings (`textures\Minimap\WMO\...`) are not made.

## Other files made from the rest

This is not made yet. The client reads it, and it goes stale when what it is made from changes:

| | Made from | When it is old |
|---|---|---|
| `World\Model.blob` | the bounds of the M2 models | a new model has none until it is loaded; nothing worse is known |

## Where it comes from

Blizzard's `mopaq.exe` and `Signature.exe` survive with Warcraft III's source, and their debug information names the
source files. The directories, the files and the functions are from there:

- `Tools/MoPaq`: `h/mpqapi.h`, `src/MPQAPI.cpp`, `src/encrypt.cpp`, `src/sign.cpp`, `mopaq/mopaq.cpp`,
  `mopaq/fflags.cpp`, `mopaq/input.cpp`; targets `Mopaq-API` and `Mopaq-Exe`
- `Engine/Tools/Signature`: `Main.cpp`, `Key.cpp`, and a file for each command
- `Engine/Tools/Blip/Blip.cpp`, and in `Engine/Source/BLPFile` `BLPWrite.cpp` and `octree.cpp`, the writing side of the
  client's `blp.cpp`. Warcraft III's writes BLP1 without DXT; the DXT part (`Images/DxtEncode.cpp`) is new
- in Storm, `SCompCompress`, `SCompDecompress` and `SSignatureGenerate`, which the client does not have, as nothing in it
  calls them

These builds are much newer than 3.3.5. What WoW's archives have differently is as in them (`mpqapi.h` lists it), and
what only later versions have is left out: Unicode file access, threads, and compressed sound, which this client cannot
read.

`MakePatch` is new, and so is its place. Blizzard had a tool for the interface's signatures, called MakeSign: the client
kept functions like `ProcessTocForMakeSign`. Nothing is known of what built the patches.

Blizzard most likely worked on plain directories and made the archives from them at the end. The archives have what a
directory gathers: files renamed to be out of the way (`area_27_25.what`, `Dungeon.chk.DELETE`), a modeler's
`123123.uvw`, and names in changing case. WoWEdit's title is "Data 4.0.0", a data directory rather than a client's
archives. That is a conclusion: no copy of the build that used it is known.

Given the game's own files and nothing else, `MakePatch` makes the `signaturefile` and the interface's MD5s that
Blizzard's 3.3.5a patch has, byte for byte but for the signatures.
