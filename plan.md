# EnhancedMapVote: design notes

EnhancedMapVote is a client-side C++ plugin for Unreal Tournament 4 (client build 3525360). It replaces the map vote
window at the end of a match. This file describes how the plugin works and what its limits are. The player guide is
[`README.md`](README.md).

## Hard rule

The plugin must not conflict with players who do not have it, and every vote must count the same. So it runs only on
the client. It adds no replicated classes, no remote calls and no content, and the network traffic stays stock.

## Design

- **Votes:** a vote goes through the stock `AUTPlayerState::RegisterVote`. Players without the plugin keep the stock
  window and see the same counts.
- **Over the stock window:** during the vote the stock dialog stays open underneath. It keeps UT's input mode and the
  mouse cursor. Our window is an engine Slate widget that sits above the stock window and below the game's messages
  and notices. It goes away when the match state changes (travel).
- **No game headers:**
  - UT and engine objects are read through CoreUObject reflection (for example `UTGameState.MatchState`,
    `MapVoteList`, `VoteTimer`, and the map info fields `Title`, `MapPackageName`, `VoteCount`, `MapScreenshot`).
  - UT and engine functions are called through their exported names, so no vtable index is assumed.
  - Only engine Slate classes are compiled in. At startup the plugin checks every Slate struct size against the
    game's reflection. If one does not match, our window stays off and the stock window works as before.
- **Size:** the window is full screen and scales by `sqrt(height / 1080)` (1.00 at 1080p, 1.15 at 1440p, 1.41 at 4K).
  UT's container is a 16:9 box, so other screen shapes keep an empty strip.
- **Saved options:** `Thumbnails`, `Favorites` (map package names joined with `;`) and `ShowChat`, in the
  `[EnhancedMapVote]` section of `Mod.ini`.

## Parts

- **Search:** case and punctuation are ignored. Three tiers, each alphabetical: prefix (of the title, the package
  name, or the name without its `DM-` or `CTF-` prefix), substring, and letters in order. Starred maps lead inside each
  tier. The search box drops the console key (`` ` `` and `~`).
- **Map list:** thumbnails or a compact list in columns. In the final round (timer 10 seconds or less) the window always
  shows thumbnails. Maps with votes also appear in a strip at the top.
- **Favorites:** a star button on each map. A favorite has a gold button at 65% opacity with a dark star. Other maps
  have a dim button with an outline star. The star pictures are in `Icons/`, and `tools/make_icons.py` draws them.
- **Close and `MAP VOTE`:** `Close` removes our window and leaves the stock window. The `MAP VOTE` button in the game
  menu calls `UUTLocalPlayer::OpenMapVote`, and the plugin cannot see the dialog it creates. So while our window is
  closed, a timer (4 times a second) searches the Slate widget tree for a `SUTMapVoteDialog`. When one appears after
  being absent, our window opens again. If the search finds nothing, our window stays closed and everything else is
  stock.
- **Chat:** the plugin subscribes to `UUTLocalPlayer::ChatArchiveChanged` through its exported registration function,
  as the stock chat panel does. It keeps the last 200 lines. A typed line goes to the player controller's stock `Say`
  or `TeamSay`, so the game applies its own length limit and spam check. The message layout (`FStoredChatMessage`) is
  declared in `ChatTypes.h` and checked before each message is read. After three failures with no success, the panel
  turns itself off. The server's welcome text (MOTD) is not shown. Names use team colors, or green without teams.
- **Player list:** it reads `GameState.PlayerArray` four times a second. It calls no game function and sends nothing.
  It groups by team, marks `(admin)` and `(spec)`, and redraws only when something changed. The log gets counts, never
  names.
- **Thumbnails for missing maps:** the zip holds PNG pictures in `Thumbnails/<MapName>.png`. The plugin uses one only
  when the game has no screenshot for that map. It finds the folder from its own DLL location. Slate reads the file, so
  the plugin checks every PNG first (size, signature, chunks, CRCs, dimensions) because a damaged file can crash the
  game. A checked file is remembered for the rest of the game run. `tools/extract_thumbnails.py` makes the pictures
  from map paks (384 pixels wide by default).
- **The map list arrives slowly:** with 255 maps, the list reaches the client in about 3 seconds. Our window opens at
  once and fills in as maps arrive. The stock window waits for the whole list and then builds it in one step. See
  [`docs/map-list-arrival-findings.md`](docs/map-list-arrival-findings.md).

## Source

`EnhancedMapVote/Source/EnhancedMapVote/Private/`:

| File | Content |
|---|---|
| `EnhancedMapVoteModule.cpp` | Takeover of the vote and feeding the window |
| `MapVoteGame.*` | Reflection and exported functions |
| `SMapVoteWindow.*` | The window |
| `ChatFeed.*`, `ChatTypes.h` | Chat |
| `PlayerList.*` | Player list |
| `StockDialog.*` | Search for the stock vote dialog |
| `Thumbnails.*`, `ThumbnailRules.h` | Shipped pictures and the PNG checks |
| `MapVoteSettings.*` | Saved options |
| `Rules.h` | Logic without engine types, tested offline |

`tests/run_tests.py` runs 444 offline checks of the logic in `Rules.h` and `ThumbnailRules.h`.

## Known limits

- A click in the empty strip outside the 16:9 box takes the keyboard away. Escape works again after a click on the
  window.
- After `Close`, a second Escape does not close the stock window.
- `MAP VOTE` while the stock window is still open does nothing in stock code, so the plugin cannot notice it. The
  player closes the stock window first.
- A player named exactly `Player` who types `<UT.` is hidden in our chat panel.
- The game silently drops a chat line that is sent too soon after other lines. A line that starts with `/` is sent as
  chat, not run as a command.
- Two maps with the same short name in different folders share one shipped picture.
- Shipped pictures stay in video memory until the game closes (estimated, not measured).
- A map name with unusual characters (brackets, `+`) was tested only offline.

## Not built

Number-key voting, a player-count hint for each map, a game-mode rank on each player row, and click actions on a player
row.
