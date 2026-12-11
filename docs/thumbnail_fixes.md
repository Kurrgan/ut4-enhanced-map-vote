# Thumbnail fixes: plan and progress

Branch `thumbnails`. Fixes for an edge-case review of the shipped-thumbnail proof of concept (2026-12-10, an Opus
agent reading our code and the source mirror). The review ran nothing in game. Its crash findings were spot-checked in
`PngImageWrapper.cpp` of the mirror (header read with no `setjmp`; UT builds Shipping with checks on).

Status marks: **[done]** finished and verified, **[built]** written and checked offline, not yet seen in game,
**[next]** the next step, **[todo]** not started.

## Progress

| Step | What | Status |
|---|---|---|
| 1 | Reject bad image files before Slate sees them (crashes, every-frame retry) | [done] |
| 2 | Find the `Thumbnails` folder from the plugin's own DLL | [done] |
| 3 | Never show our picture for a map the player has | [done] |
| 4 | Accept every legal map name | [built] |
| 5 | Extractor: pair each map with its own screenshot, report duplicates | [done] |
| 6 | Test client run | [done] |

## Step 1: check every PNG before using it

**Problem:** Slate reads the file itself and the engine does not survive a bad one. A cut-off file fails an assertion;
a damaged header throws with nothing to catch it; a huge image would run out of memory. A file that fails more
gently (empty, a renamed JPG) is read again on every frame.

**Change:** in `Thumbnails.cpp`, read the whole file and check it before making the brush. If any check fails, return
null (the name tile) and log one line. Put the check itself in a header without engine types, like `Rules.h`, so it can
be tested offline.

The file passes only if all of these hold:
- size is at most 4 MB;
- it starts with the PNG signature;
- the first chunk is `IHDR`, 13 bytes long;
- width and height are 1 to 1024, 8 bits per channel, RGB or RGBA, not interlaced;
- every chunk fits inside the file and its CRC is right;
- the only critical chunks are `IHDR`, `IDAT` and `IEND`, with at least one `IDAT`;
- `IEND` is the last thing in the file.

**Not covered:** a file with correct CRCs but nonsense compressed data. It cannot happen by accident (damage breaks the
CRC), and per the mirror the engine fails without crashing, though it retries every frame.

**Offline test** (`tests/RulesTest.cpp`): the three extracted PNGs pass. These fail: empty file, only the signature,
cut in the middle, cut inside `IEND`, one flipped byte in `IHDR` and one in `IDAT`, a JPG renamed to `.png`, a
20000 x 20000 header, extra bytes after `IEND`.

## Step 2: find the folder from the plugin's own location

**Problem:** the path is fixed to `Plugins/EnhancedMapVote/Thumbnails`. The engine also loads plugins from nested
folders (what "Extract All" tends to create), where no pictures would be found, or an older copy's would.

**Change:** ask Windows for the path of our own DLL (`GetModuleHandleExW`, `GetModuleFileNameW`; `kernel32` is already
linked), go up from `Binaries/Win64`, add `Thumbnails`. Skip a path too long for an `FName` (1023 characters). Log the
folder's existence once, not its path (it can hold the user's name).

## Step 3: the game's screenshot wins, also while it is loading

**Problem:** we use our file whenever the game's texture is not there *yet*. With a full set shipped, maps the player
has could show our picture first and then swap.

**Change:** read the map info's `MapScreenshotReference` by reflection. If that texture's `.uasset` file exists on
this PC (loose or in a mounted pak), use only the game's texture: name tile until it loads, then the redraw that
already exists. Use our file only when it is absent.

Changed from the first plan: not `FPackageName::DoesPackageExist`. The client exports it, but per the mirror it hits
a `verify`/`ensure` on a malformed name, and this string comes from the server.

## Step 4: accept every legal map name

**Problem:** the name filter allows only letters, digits, `- _ .`, so a map with `( ) [ ] +` and the like never gets its
picture. (Only the picture: such maps list and take votes normally.)

**Change:** reject only what is unsafe in a file name: `\ / : * ? " < > |`, control characters, `..`, empty or over
128 characters, and Windows device names (`CON`, `NUL`, `COM1` and so on).

**Offline test:** real-looking names with brackets and `+` pass; path tricks and device names fail.

## Step 5: extractor

All in `tools/extract_thumbnails.py`. Do this before running it on the hub's full set.

- **Pairing:** today the screenshot comes from the first registry tag and the file name from a separate guess at the
  map. Read `ScreenshotReference` from each `.umap` itself (expected on its level summary object; confirm on the four
  sample paks first), so a pak with several maps or sublevels cannot mix them up.
- **Duplicates:** if two paks produce the same file name, keep the first and list the clash at the end.
- **Old files:** list PNGs in the output folder that this run did not produce.
- **Small gaps:** read UTF-16 registry or property strings; reject bulk data flag `0x200`; keep output within what
  step 1 accepts.

**Test:** the four sample paks give the same three PNGs, byte for byte, and Erase B9 is still skipped. A made-up case
covers the duplicate report.

## Step 6: test client run

Same setup as the proof of concept (server `emv-thumb1`; `../ut4_blueprint_maker/docs/plugin-workflow.md`, "Showing an
image file from a plugin").

1. **Before the fix, optional:** with the old build, a cut-off PNG should crash the test client. This shows the test
   really exercises the bug.
2. Genku's PNG cut in half, FaceMash's replaced by an empty file, TomBennett's left good: no crash, two name tiles, one
   picture, one log line per bad file.
3. The plugin unzipped one folder deeper: pictures still show.
4. A custom map the client *does* have (Genku pak in the test client, with a striped fake `DM-Genku.png`): the real
   screenshot shows, the fake never does.

## Left alone for now

| Item | Why |
|---|---|
| Thumbnail textures stay in video memory until the game closes | Bounded: about 130 to 190 MB if all of 255 are viewed |
| Possible stutter when new rows of tiles first appear | Measure with the full set first |
| Two maps with the same short name in different folders share a picture | Rare |
| Texture formats the extractor cannot decode (G8, BC5, BC7, FloatRGBA) | It says so; handle one if a real map needs it |
| JPEG support | User: not now (2026-12-10) |

## Not part of these fixes, still needed for release

Collect the hub's map paks and extract them into `build/thumbnails/`; update the READMEs.
(Done 2026-12-10: `release/make_zip.py` packs `build/thumbnails/*.png` as `EnhancedMapVote/Thumbnails/`; tried in a
throwaway copy with the three samples.) Change the version before building a real zip, or it replaces 0.2.4's.

## Log

- 2026-12-10: review done, plan written.
- 2026-12-10: steps 1 to 5 written. Offline tests 433 of 433 (checks in `ThumbnailRules.h`; every cut length and every
  single damaged byte of a test PNG is rejected; the three extracted pictures pass). The plugin builds (DLL in
  `build/stage-thumbnails`, not yet installed in the test client). Extractor on the four sample paks: three PNGs byte
  identical to the proof of concept, Erase B9 skipped; a copied pak is reported as a duplicate and a stray PNG as old.
- Each picture file is now read and checked once per game session; with a full set that all happens when the first
  vote window is built. Watch for a hitch (with the stutter item above).
- 2026-12-10, test client round 1 (server `emv-thumbfix1`, client `20261210-204000`, DLL `CB3E3C51`), plugin one folder
  deeper than usual: Genku's PNG cut in half, FaceMash's empty, TomBennett's good. User screenshot: TomBennett's
  picture, name tiles for Genku, FaceMash and Erase B9, no crash. Log: folder found, `not used (cut off)`,
  `not used (not a PNG)`. Steps 1 and 2 pass (items 2 and 3 of step 6). Round 2 (item 4) not yet run.
- 2026-12-10, round 2 (server `emv-thumbfix2`, client `20261210-204534`, same DLL), Genku's pak in the test client and a
  striped fake `DM-Genku.png`: the user's screenshot shows the real Genku picture; the log shows the pak mounted and
  `from file` lines only for FaceMash and TomBennett. Step 3 passes (item 4 of step 6). Step 4 (unusual map names) is
  covered by the offline tests only; no sample map has such a name.
