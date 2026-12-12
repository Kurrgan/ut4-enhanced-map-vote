# How the map list arrives, and how thumbnails load (2026-12-11)

These notes come from a hub test of 0.3.1 (255 maps), a screen recording of it, a read of the plugin code, and a read of
the stock vote dialog in the public source mirror. No code was changed. Each fact is marked as one of these:

- [seen]: seen in the recording or in a test.
- [code]: read in the plugin code or in the mirror.
- [inferred]: a conclusion that no test has confirmed.

## Decision

The user decided to keep the current behavior: the window opens at once and fills in as the maps arrive. The options
are in the section "Options for the wait" if the question comes back.

## How the list reaches the client

- The server sends the map list to each client again at every vote. The second vote of a hub test behaved the same as
  the first. [seen, user]
- With 255 maps, the count in the search box grew in steps of about 18 maps every quarter second: 71, 90, 109, 128, 146,
  164, 181, 199, 219, and on to the full list. The whole list needs about 3 seconds. [seen, recording at 8 frames per
  second, 1080p]
- The earlier timing from the game log was 2.5 to 2.8 seconds. The two numbers agree.
- The pace is set by the server and the network. The plugin can only draw what has arrived. [inferred] Nobody has
  looked at how the server paces the list, and nothing says that a server setting for it exists.
- Pictures that are already loaded do not shorten the wait. This is why the second vote was not faster. [seen, inferred]

## The stock window does not stream

- The stock dialog (`SUTMapVoteDialog`) builds its map list only when `IsMapVoteListReplicationCompleted()` is true.
  Until then, its map area stays empty. It builds every map in one step. [code, mirror]
- The recording agrees: the stock window shows an empty black map area while the list arrives. [seen]
- So the stock window waits the same 3 seconds. It only hides the wait behind an empty box.
- A comment in `EnhancedMapVoteModule.cpp`, in the block that decides when to open ("fill it in as the maps come, as
  the stock window does"), is wrong. The stock window does not do that. The comment is not corrected yet.

## Why the tiles seem to change pictures while the list fills

- The list is sorted by title. Each batch of maps lands in the middle of the alphabet and pushes the tiles after it. A
  tile position that showed map A then shows map B. [seen, code]
- In the recording, no tile showed a wrong picture for its own map name. Each map keeps its own picture, because the
  pictures are stored by map package name. [seen, code]
- Favorites stay at the front, but they also move when a new favorite arrives. [seen]
- A second effect: a map that has its pak shows a dark tile with only its name until the game's own picture has loaded.
  In the recording, this took about a quarter of a second. The redraw for late pictures runs at most once per second.
  [seen, code]
- Two causes in the code are possible but were not seen: a map picture reference that arrives later than the map name
  (our thumbnail would show first, then the game's own picture), and the first draw of each PNG file, when Slate reads it.
  [inferred]

## How the thumbnail folder is used

- The plugin never lists the `Thumbnails` folder. For each map in the vote, it builds the file name
  `Thumbnails/<MapName>.png` and asks whether that one file exists. Extra pictures for maps that are not in the vote
  are never opened and cost no run time. [code]
- If the player has the map, the plugin skips the file check for it, because the game's own picture wins. [code]
- A file is read and checked (PNG check) once per game run, then remembered. [code]

## How long the pictures stay in memory

- Our file pictures are kept in a list inside the plugin DLL that is never freed, and Slate keeps each loaded picture
  in video memory. So from the second vote on, those pictures need no file read, no check and no loading. [code,
  inferred for Slate]
- The game's own screenshots are held only while our window is open, then released. They load again at each vote. [code]
- The pictures probably stay until the game process exits. The DLL stays loaded when the player leaves a hub or returns
  to the main menu, and no code frees them. Nobody has tested this. [inferred]
- Estimate: about 0.3 MB per picture at 384 pixels wide, so about 75 MB for 255 pictures. This is not measured.

## Options for the wait

| Option | What changes | Trade-off |
|---|---|---|
| Current behavior (kept) | The window opens at once and fills in | Tiles shift for about 3 seconds, but the player can vote early |
| Redraw less often | New maps show about every 0.5 to 1 second | Fewer jumps, bigger steps |
| Hide the map area until complete | The window opens at once, the map area says `Loading maps... 146 of 255`, and the list appears in one step | The stock timing with visible progress, and no jumping. No voting for about 3 seconds |
| Wait for the whole list before opening | The behavior of 0.2.4 | Nothing shows for 3 seconds |
| Speed up the server | Change how the server sends the list | Unknown whether a setting exists. The plugin cannot do it |

## Open

- Measure video memory over two votes and a trip to the main menu in a client run, to confirm the pictures stay and
  when they go.
- Read the plugin lines of a hub game log to see the `N of M maps there when the window opened` line and the order of
  the `thumbnail from file` lines. [not done]
- Correct the wrong comment in `EnhancedMapVoteModule.cpp` when code is next changed.
