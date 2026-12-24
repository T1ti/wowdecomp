# Archives, signatures and patches

The tools that turn changed data into something the client loads. They are built with the project
(`WOWDECOMP_DEPLOY_TOOLS`, on by default on Windows) into `bin/Win`. The client does not depend on them.

| | | |
|---|---|---|
| `MakePatch` | `WoW/Tools/MakePatch` | a directory of files to a finished patch archive: the one to use day to day |
| `mopaq` | `Tools/MoPaq` | makes, changes, lists and extracts MPQ archives |
| `Signature` | `Engine/Tools/Signature` | makes keys, signs and verifies files |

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

This is enough for any client as long as the patch does not change the interface (`Interface/GlueXML`,
`Interface/FrameXML`). For that, the client needs its own keys, or to be built with `WOWDECOMP_DISABLE_SIGNATURE_CHECKS`.

### Minimaps

The client finds a minimap tile through `textures\Minimap\md5translate.trs`, which gives the file its name: the MD5 of
the `.blp` file, plain and in lower case. Tiles in a patch directory keep the readable name, as above; `MakePatch`
renames them and updates the list.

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

## Where it comes from

Blizzard's `mopaq.exe` and `Signature.exe` survive with Warcraft III's source, and their debug information names the
source files. The directories, the files and the functions are from there:

- `Tools/MoPaq`: `h/mpqapi.h`, `src/MPQAPI.cpp`, `src/encrypt.cpp`, `src/sign.cpp`, `mopaq/mopaq.cpp`,
  `mopaq/fflags.cpp`, `mopaq/input.cpp`; targets `Mopaq-API` and `Mopaq-Exe`
- `Engine/Tools/Signature`: `Main.cpp`, `Key.cpp`, and a file for each command
- in Storm, `SCompCompress`, `SCompDecompress` and `SSignatureGenerate`, which the client does not have, as nothing in it
  calls them

These builds are much newer than 3.3.5. What WoW's archives have differently is as in them (`mpqapi.h` lists it), and
what only later versions have is left out: Unicode file access, threads, and compressed sound, which this client cannot
read.

`MakePatch` is new, and so is its place. Blizzard had a tool for the interface's signatures, called MakeSign: the client
kept functions like `ProcessTocForMakeSign`. Nothing is known of what built the patches.

Given the game's own files and nothing else, `MakePatch` makes the `signaturefile` and the interface's MD5s that
Blizzard's 3.3.5a patch has, byte for byte but for the signatures.
