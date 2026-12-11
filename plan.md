# EnhancedMapVote plan (renamed from MapVotePlus, 2026-12-03)

Client-side C++ plugin for UT4 (client build 3525360) that replaces the end-of-match map vote window. Moved here
from the planning session on 2026-12-03; status marks are kept up to date in this file.

Status legend: **[done]** finished and verified, **[next]** the next step, **[todo]** not started.

**Where we are (2026-12-05):** version 0.2.0 (chat column, player list, design pass) is published on the GitHub
releases page (`EnhancedMapVote-0.2.0.zip`, DLL SHA256 `E7D3BC62...BBDA70A`). It passed in the test client and has
not been tried on a hub. Versions use three numbers from 0.2.0 on; the first release is tagged `v0.1`.
**Next step: hub trial (user).** 0.2.1 (one `Close` button, `MAP VOTE` reopens our window) passed in the test client
and is the current release. Open request: thumbnails for nominated maps in thumbnail view.

**0.2.4 (2026-12-09):** fixes for an outside review of 0.2.3, passed in the test client and on a hub. See
`docs/review-fixes-findings.md`.

## Goal (from the user)

On the user's hub, the stock vote window shows large thumbnails sorted alphabetically. Most players lack most map
paks, so most thumbnails are black, and finding one map among many is slow. The plugin adds:

1. a **fuzzy search** box that narrows the list as you type;
2. the **nominated maps** (maps with votes) and their live counts at the top;
3. a **toggle** between a compact text list (the default, user's choice) and a thumbnail grid;
4. a way back to the stock window: **Close** (user, 2026-12-05; it replaces the earlier `Classic vote` button).

**Hard rule:** it must not conflict with players who don't have the plugin, and every vote counts the same.
The official Epic UT source is not available (user, 2026-12-03); we build against the public mirror, corrected
against the shipped client.

## Design (as built)

- **Client only, nothing on the server.** No replicated classes, RPCs or content, so the network traffic is stock.
  Votes go through the stock `AUTPlayerState::RegisterVote`, so they count exactly like stock-window votes, and
  players without the plugin keep the stock window and see the same counts.
- **Over the stock window, not instead of it:** during `MapVoteHappening` the stock dialog stays open underneath (it
  keeps UT's UI input mode and mouse cursor). Our window is an engine Slate widget added to the game viewport above
  it (`UGameViewportClient::AddViewportWidgetContent`, z-order 250; UT dialogs use 200). Close removes our layer and leaves
  the stock window (see "Close and MAP VOTE" below). Our layer is removed when the match state changes (travel).
- **No game headers:**
  - UT and Engine objects are read through CoreUObject reflection (`UTLocalPlayer.PlayerController`,
    `PlayerState`, `ViewportClient`, `UTGameState.MatchState/MapVoteList/MapVoteListCount/VoteTimer`, map info
    `Title/MapPackageName/VoteCount/MapScreenshot`).
  - UT and Engine functions are called through their exported decorated names (`GetProcAddress`), so no vtable index
    is assumed.
  - Only engine Slate classes are compiled in. Their vtable was checked against the client, and every Slate struct
    size is checked at startup against the game's reflection; any mismatch disables our window (stock stays).
- **Fuzzy search:** case and punctuation ignored. Three tiers, each alphabetical: prefix (of the title, the short
  package name, or the name without its `DM-`/`CTF-` prefix), substring, letters in order.

Source: `EnhancedMapVote/Source/EnhancedMapVote/Private/` (`EnhancedMapVoteModule.cpp` takeover and feeding,
`MapVoteGame.*` reflection and exports, `SMapVoteWindow.*` the window, `ChatFeed.*` and `ChatTypes.h` the chat,
`MapVoteSettings.*` saved options).
Build: the library's `tools/ut4sdk/build_plugin.py` (see its `docs/plugin-workflow.md`):
```
python -B <library>/tools/ut4sdk/build_plugin.py --mirror D:\UT4Mirror --game "C:\Program Files\UnrealTournament"
    --plugin EnhancedMapVote --out build/stage --deps Core,CoreUObject,SlateCore,Slate,InputCore,Json
```

## Stages

### Stage 0: build kit [done 2026-12-03]

- [done] Read NetcodePlus for patterns; dumped client exports and the imports of working client plugins.
- [done] Visual Studio 2017 Community with the v140 toolset and the Windows 8.1 and 10 SDKs (installed by the user).
- [done] Mirror `JimmieKJ/unrealTournament` `clean-master` (4.15 CL 3228288) at `D:\UT4Mirror`. Its dependency
  download is gone (Epic's CDN answers 403), so the planned engine build was replaced by compiling directly against
  mirror headers.
- [done] Kit in the library's `tools/ut4sdk/`: `pe_symbols.py`, `stub_uht.py`, `build_plugin.py`,
  `vtable_dump.py`.
- [done] Module manifest: optional for client plugins. A module API version resource (`RCDATA 191`, "3525109") is
  required.
- [done] Gate: the hello plugin loaded in the test client; the reflected `MapVoteList` offset matched (0xa30).

### Stage 1: hello vote [done 2026-12-03]

- [done] The isolated test server runs the stock vote (37 s after `EndGame`, 18 DM maps, `?NextMap=1` travel).
- [done] In the test client the plugin closed the stock window, reopened it, and voted through `RegisterVote`; the
  server counted it and travelled to the voted map.

### Stage 2: the window [done 2026-12-03]

- [done] Window over the stock dialog: header and countdown, search, "n of N maps", nominated strip, compact list,
  thumbnail toggle, Classic, Close. Votes from our window counted on the server next to a fixture's vote; the
  nominated strip showed both; my vote highlighted green (user screenshots, `<library>/build/mapvote/screenshots/`).
- [done] Fuzzy search tried by the user ("seems to work nice"); a self-test of the tiers passes in the client log.
- [done] Window removed cleanly when the server travels.
- [done] Panel fully opaque (alpha 1.0; user confirmed).
- [done] Thumbnail view (user): screenshots appear, search works in it, toggling both ways works. The name tile for
  a map without a screenshot was **not seen** (the test client has every stock map); check it in the hub trial.
- [done] Close (user): both windows go away, ours stays away, MAP VOTE in the menu opens only the stock window, and
  a vote cast there ended the vote.
- [done] Final round (user): the label appears and the list drops (server: 18 maps to 3).
- Testing used a 120 s vote: `MapVoteTime=120` in the test server profile's `Game.ini`, written before the start
  (the profile is removed after each run). DLL tested: SHA256 `52EB2796...73F57`.

### Stage 3: wider tests [partly done 2026-12-03]

- [done] A run with the plugin folder moved out is stock (user: only the stock window, behaved normally; the vote
  travelled to the picked map; no plugin lines in the client log).
- [done] Late join during a vote (user disconnected while the vote ran and rejoined): our window opened again; in
  the log a vote cast after rejoining travelled to the voted map.
- [done] A second vote in one client session comes up clean (user checked all five: empty search box, compact list,
  no stale highlight, counts 0, fresh countdown). Client `20261203-210645`, server `mapvote-stage3b`.
- [todo] Spectators (no window, as in stock): **moved into the hub trial** (user). The test attempt was inconclusive:
  with only a spectator and a fixture, the client went from `WaitingPostMatch` straight to `WaitingTravel`, so no
  vote ran at all (probably no counted player; inferred).
- [todo] Hub trial by the user: many maps (open time, typing lag), missing maps (name tiles), players with and
  without the plugin, counts and winner compared, together with UTVotingMod if the hub runs it.
- Records: client `20261203-204937` (no plugin) and `-205450`, server `mapvote-stage3`, receipts
  `seq-mapvote-stage3-stock-20261203-205224`, `-latejoin-20261203-205634` (invalid: `end` sent to an empty server
  that was not in a running match) and `-latejoin2-20261203-205832`. Tripwire clean, install hashes identical.

### Stage 4: release [0.1 pre-release 2026-12-04; 0.2.0 released 2026-12-05; hub trial next]

Current zip: `build/release/EnhancedMapVote-0.2.0.zip` (published 2026-12-05, GitHub release `v0.2.0`; zip SHA256
`1087A8C3...6E626`). Only the `.uplugin` version changed after the last tested run; the DLL is the tested one.
Release steps: set `VersionName` in the `.uplugin`, update `release/README.txt` and `README.md`, build (or copy the
`.uplugin` into `build/stage/EnhancedMapVote/`), `python -B release/make_zip.py`, check the zip for local paths and
names, commit, push, `gh release create`. The older MapVotePlus notes below are history; the DLL path cleanup is done.

- [done] `python -B release/make_zip.py` writes `build/release/MapVotePlus-0.1.zip` (uplugin, the tested DLL,
  `README.txt` from `release/` with the DLL's SHA256). Not yet installed from the zip anywhere.
- [done] The DLL no longer records the project or debug-file paths (EnhancedMapVote build).
- [done 2026-12-06] Mirror header folder paths are gone from the DLL (`/d1trimfile` in the build kit; checked: no drive
  letter or mirror name left). Not yet in a release zip.

## Full screen, scaling, saved options [tested in the test client 2026-12-03; hub trial next]

Approved plan (user). Hub trial of the earlier build: it works on hubs (255 maps listed); on 4K the 1200 x 860
pixel box was small. The other hub checks (spectator, console, typing lag, name tiles, players without the plugin)
were not reported.

- **Cause:** we add our widget with the engine's `UGameViewportClient::AddViewportWidgetContent`; UT's override puts
  stock dialogs on a 1920 x 1080 layer scaled to the screen (`SUTAspectPanel`). We keep the raw route (covers any
  screen shape) and scale ourselves.
- **Decisions (user):** scale `sqrt(height / 1080)` (1.00 / 1.15 / 1.41 at 1080p / 1440p / 4K); compact list in
  several columns with larger text; rename from MapVotePlus before release; chat comes later.
- Built: full-screen opaque panel in an engine `SDPIScaler` (size checked at startup), columns ordered left to
  right, one persistent scroll box (the old code made a new one on each vote change), star buttons, saved
  `Thumbnails` and `Favorites` in `Mod.ini` `[EnhancedMapVote]` (`FPaths::GeneratedConfigDir()`, as NetcodePlus).
- The build now records no project or PDB paths in the DLL (mirror header paths remain).
- [done] Test client (user): full screen at 1080p, 1440p and 4K looks good; stars turn gold and move first without
  voting; search; the list holds its position when starring; Classic.
- **Bug found and fixed:** stars after the first were lost on restart. We joined them with `|`, which the engine's
  ini reader treats as a line break (`FParse::LineExtended`). Separator is now `;`. Retest across a restart.
- [done] Retest of the fix: 4 stars saved, game restarted, 4 read back (client `20261203-223236`). Close followed by
  MAP VOTE also passed. Server `emv-1`; receipts `seq-emv-vote1-` to `seq-emv-vote6-`; tripwire clean, install
  hashes identical. Tested build: DLL SHA256 `3DDA8881...00297D0`.
- [done] First hub look at this build (user, real game at 4K, 2026-12-03): "looks great", loads fast. Their
  screenshots show 255 maps, five compact columns, nine thumbnails per row, starred maps first, and name tiles for
  maps without a screenshot.
- [next] The user tests it privately over the next few days. Still unreported: typing and scrolling lag,
  spectator, console while the window is up, list position on a busy vote, players without the plugin.

## Close and MAP VOTE [passed in the test client; released as 0.2.1 on 2026-12-05; hub trial next]

Requested by the user, approved plan. Client only, no function hooks.

- **One button:** `Classic vote` is gone. `Close` now does what it did: our window goes, the stock window stays.
- **Stock `MAP VOTE` button** (game menu during the vote): it opens the stock window as before, and ours comes back
  over it.
- **How we notice:** the button only calls `UUTLocalPlayer::OpenMapVote`, and the dialog is held in a member that
  reflection cannot see. While ours is closed, the 4 Hz tick searches the Slate widget tree for a widget of type
  `SUTMapVoteDialog` (`StockDialog.cpp`; level by level, at most 5000 widgets). The step from absent to present
  reopens ours. If the search never finds it, ours stays closed and everything else is stock.
- **Known limit:** `MAP VOTE` while the stock window is still open does nothing in stock code, so there is nothing to
  notice. The player closes the stock window first.
- **Static checks:** builds; the only new imports are `FSlateApplication::GetInteractiveTopLevelWindows` and
  `SWidget::GetType`; `SMapVoteWindow` vtable 66 slots; the client's `FChildren` tables have the slot order of the
  mirror header. `ClientHideMapVote` is no longer resolved. DLL SHA256 `59C3507F...FA23143`.
- [done] Test client, two rounds (client `20261205-095826`, server `emv-close1`, DLL `59C3507F...FA23143`; receipts
  `seq-emv-close-round1-` and `-round2-20261205-*`). User: no `Classic vote` button; `Close` leaves the stock window;
  closing it and then `MAP VOTE` brings both back, repeated; the known-limit case behaves as described. Round 1:
  voted from our window (DM-Focus), travelled there. Round 2: voted from the stock window (DM-Backspace), our window
  showed the vote after reopening, travelled there.
- Log: each reopen came with `stock vote window open` and `opened again by the player`; the search looked at 26 to
  119 widgets. Installed game files unchanged.
- [todo] Not run with this build: a late join during a vote (that code did not change), a hub, a spectator.
- [done] Released as 0.2.1 (user asked, 2026-12-05): `build/release/EnhancedMapVote-0.2.1.zip`, zip SHA256
  `4C747890...9F91D`, DLL `59C3507F...FA23143` (the tested build; only the `.uplugin` version changed).
- [next] Hub trial by the user.

### Requested changes

- [done 2026-12-06] (user, 2026-12-04) In thumbnail mode, show thumbnails for the nominated maps too. `RebuildNominated`
  (`SMapVoteWindow.cpp`) currently draws the same text buttons in both views.

### Polish seen in the hub screenshots (suggestions, not yet asked for)

- Compact rows: a long title runs into the short package name ("Deep Blue Astra...DM-DeepBlueAstral_20241229").
  The title needs to clip before it, or the package name needs to go when space is short.
- Thumbnail captions clip long titles against the vote count.
- The thumbnail grid leaves an unused strip on the right; it could be centred or the tiles stretched.
- Chat feed and chat entry in our window: built, see "Chat panel" below.

## Chat panel [done in the test client 2026-12-05; hub trial next]

Approved plan (user). Stock logic only: no function hooks, no server part. The user chose a right-hand column and a
saved Chat toggle, shown by default.

- **Receive:** `ChatFeed.cpp` subscribes to `UUTLocalPlayer::ChatArchiveChanged` through the exported
  `RegisterChatArchiveChangedDelegate`, as the stock chat panel does. It listens all session and keeps 200 lines, so
  the window opens with the recent chat.
- **Send:** Enter calls the player controller's stock `Say` or `TeamSay` UFunction (`FindFunction` plus
  `AActor::ProcessEvent`). The game applies its own 384-character limit and spam check. No console parsing.
  Difference from stock: a line that starts with `/` is sent as chat, not run as a console command.
- **One layout we declare ourselves:** `FStoredChatMessage` (`ChatTypes.h`), not reflected. Checked statically in the
  shipped client (library `docs/plugin-workflow.md`). At runtime each message is checked before its strings are
  read; three failures with no success turn the panel off ("Chat unavailable. Use Classic vote to chat.").
- **Window:** chat column 440 units wide; `Hide chat` / `Chat (n)` button saved as `ShowChat` in `Mod.ini`; `All`
  and, in team games, `Team`. With chat shown the compact list has one column less: 2 instead of 3 at 1080p, 3
  instead of 4 at 1440p, 4 instead of 5 at 4K (computed from the layout code, not yet seen).
- **Checks done (static):** builds; new imports are only those of this feature; `SMapVoteWindow` vtable still 66
  slots; a constructor-write size check was added for `SScrollBar`, which we now allocate. DLL SHA256
  `F8F509E6...B304A`, staged into the test client copy. The release zip still holds the tested 0.1 build.
- **First test client run (2026-12-04, DLL `F8F509E6...B304A`, client `20261204-232925`, server `emv-chat1`):**
  - Log: chat exports ok, self-tests pass, `SScrollBar` size check passes, first message passed the layout check;
    28 lines passed to `Say`; no plugin warnings; the vote counted and the server travelled to the voted map.
  - User: chat typed before the vote was in the window; a server notice appeared; nothing looked out of place.
    After sending fast, lines stopped appearing with **no warning** until a pause. That is stock: the shipped
    `Say` drops a rejected line silently (library `docs/plugin-workflow.md`).
  - User: a stock bot's line (sent by the server's chat call) appeared during a match.
  - Second vote (same session, after an AFK kick and a rejoin during the vote): a bot's line sent during the vote
    showed in the window; with chat hidden the button showed `(1)` (user).
  - Third and fourth votes: own lines sit on the lighter strip (user screenshot; shade is fine for now), the box
    keeps focus after Enter, and `Classic vote` looks good (user). Server `emv-chat1` stopped.
- **Name colors (user, 2026-12-04) [done, see the runs below]:** the name is bold, left of the message: the speaker's
  team color (red, blue, gold for a fourth team), green without a team (deathmatch). The team comes from the
  message's `TeamNum`. DLL `20E301E7...BEBF9`.
- **Name colors in Deathmatch (2026-12-05, client `20261205-000147`, server `emv-chat2`):** user screenshots show
  bold green names (own and bot), white text, own rows shaded, a grey server notice, and a four-line message that
  wraps under the message column. All self-tests pass in the log.
- **Team Deathmatch (2026-12-05, server `emv-chat3`):** user screenshots show their own name red, two bots blue,
  the `Team` button, a `[Team]` line with a tinted message, and an `All` line without the tag. The console key opens
  the console over our window, but its backtick is also typed into the search box (user uses the console to free the
  mouse); not changed.
- [done] README, `release/README.txt` and a new zip (the build without chat is kept as
  `build/release/EnhancedMapVote-0.1-before-chat.zip`).
- [next] Hub trial of the chat build by the user.
- Test list used for the runs above:
  1. client log: chat exports ok, both new self-tests pass, `SScrollBar` size check, `chat feed subscribed`;
  2. a line typed before the match ends is in the panel when the vote opens;
  3. a line typed in the panel comes back as an own (shaded) line;
  4. a server notice (`mapvote.js` `notice:<text>`) appears;
  5. a team game shows `Team` and team chat arrives; DM has no `Team` button; names are red and blue in a team
     game and green in DM;
  6. (done) fast repeated lines are dropped silently, as stock does;
  7. hide and show chat (list gains a column), unread count, the choice survives a restart;
  8. Classic still shows the stock window with its chat; a second vote is clean; votes still count.

## Player list [done in the test client 2026-12-05; hub trial next]

Approved plan (user, 2026-12-05). Read only: no game function is called and nothing is sent to the server.

- **Decisions (user):** the list is right of the chat and shows only while chat is shown (no toggle of its own).
  Names are colored as in chat. `(admin)` after a logged-in admin's name, `(spec)` after a spectator's; the list
  follows joins and leaves. Chat stays 440 units wide and the list (200) is added beside it, which costs one compact
  map column when chat is shown at 1440p (3 to 2) and 4K (4 to 3); 1080p stays at 2 (computed from the layout code).
  Bots are shown, with a source switch: `bShowBotsInPlayerList` in `PlayerList.h` (`false` hides them).
- **Build:** `PlayerList.cpp` reads `GameState.PlayerArray` on the 4 Hz tick: `PlayerName`, `Team` then
  `TeamIndex`, `bIsRconAdmin`, `bOnlySpectator`, `bIsInactive` (left out), `bIsABot`. Sorted by team, then name;
  spectators last. Your own row is shaded. Rows do nothing when clicked. The window redraws the list only when it
  changes; the log gets counts, never names. New imports: none. `SMapVoteWindow` vtable still 66 slots. DLL SHA256
  `D4CC78DE...054B1F`, staged into the test client copy. **The release zip does not have the player list yet.**
- **Deathmatch (server `emv-players1`, client `20261205-004156`):** log: self-test passed, 8 of 8 fields found on
  the shipped client; 3 shown (1 admin, 2 bots), 4 after a bot joined during the vote, 1 after all bots left. The
  admin was the user, after `rconauth`. The vote counted.
- **Team Deathmatch (server `emv-players2`):** log: 5 shown (1 admin, 4 bots), bots two per team. The user toggled
  chat and the view several times. User, after both rounds: "everything looks good". Installed game files unchanged;
  tripwire clean.
- **Not verified:** `(spec)` in game (bots cannot spectate; covered by the self-test and the field check), joins
  and leaves of human players, a spectator or admin who is another player, a full server (list scrolling, long
  names). `Classic vote` and `Close` were not clicked in this session (that code did not change).
- **Design pass (2026-12-05, user: the player box did not line up with the chat box).** Chosen by the user: one typing
  row under both boxes; team headings; smaller grey `(admin)` / `(spec)`; darker boxes with a thin edge; the whole
  window aligned (titles on the search row's line, the map list's scroll bar in its own gutter, thumbnails stretched
  to fill the row). DLL SHA256 `6FDD2B54...D6C918`. Team Deathmatch, server `emv-design1`: user "looks very good",
  things line up, `Compact list` and `Hide chat` work. The `SPECTATORS` heading is not seen in game.
- **Quieter team headings (2026-12-05):** small regular grey text followed by a faint rule in the team color. DLL
  SHA256 `E7D3BC62...BBDA70A`, server `emv-quiet1`, client `20261205-010742`: user "this looks fantastic". Tripwire
  clean, installed game files unchanged.
- [done] Released as 0.2.0 (user asked, 2026-12-05). [next] Hub trial by the user.

### Worth exploring later (user, 2026-12-05; not asked for yet)

- Game-mode rank on each row, as stock: the badge (silver bars) and the number. Stock uses
  `AUTPlayerState::GetBadgeFromELO` with the game mode's default object; whether the client exports what we need is
  not checked.
- XP rank stars above the badge: stock uses `GetPrevXP`, `GetLevelForXP` and `GetStarsFromXP`; not checked either.
  Both need UT's style brushes for the images. The avatar (yellow face) is not wanted.
- Click actions on a row, as the stock menu: whisper (`@name ` in the chat box; the server turns such a line into a
  direct message), kick vote, admin kick or ban. Read the stock menu code first.

## Ideas, not in v1 (suggestions only)

Number-key voting, a player-count hint per map.

Offered, not decided (2026-12-05): ignore the console key's backtick in the search box; our own "not sent" notice
when a typed line does not come back (a guess, since the game drops spam silently). The shade of own chat rows is
fine for now and may be tweaked later (user).
(Remembering the view choice is done: saved options, see above.)

## Records

- 2026-12-03, stage 2 finish: client `20261203-202843`, server `mapvote-stage2b`, receipts
  `seq-mapvote-stage2b-round1-20261203-203203`, `-round2-20261203-203609`, `-round3-20261203-204155`; sequences
  `<library>/build/mapvote/round1.json` to `round3.json`. Tripwire clean, install hashes identical.
- Test receipts (library `build/env/frida/receipts/`): `seq-mapvote-timeline-20261203-192137`,
  `seq-mapvote-stage1-20261203-193248`, `seq-mapvote-stage2-20261203-195103` and `-195635`.
- Client runs (library `build/clienttest/`): `20261203-191354` (gate), `-193052` (stage 1), `-194758` (stage 2).
- Server sequences (library `tools/frida/sequences/`): `mapvote_start.json`, `mapvote_timeline.json`,
  `mapvote_stage1.json`, `mapvote_stage2.json`; tail `tools/frida/tails/mapvote.js`.
- Chat test (2026-12-04 and -05): servers `emv-chat1` (DM), `-chat2` (DM), `-chat3` (TDM); clients
  `20261204-232925`, `20261205-000147` and the later session; receipts `seq-emv-chat-*`; sequences
  `<library>/build/mapvote/chat-*.json`; user screenshots in their own screenshot folder (not copied).
- Player list test (2026-12-05): servers `emv-players1` (DM), `-players2` (TDM); client `20261205-004156`; receipts
  `seq-emv-players-start-`, `-joinleave-`, `-tdm-20261205-*`; sequences `<library>/build/mapvote/players-*.json`.
- Workflow and kit findings: the library's `docs/plugin-workflow.md`. Study: `docs/map-vote-study.md`.

## 2026-12-06: thumbnails by default
- Default view is thumbnails when no `Thumbnails=` is saved; a saved value still wins. In thumbnail mode the nominated
  strip shows tiles; compact mode keeps small buttons. The final round (timer 10 s or less, same test as the
  `FINAL ROUND` label) is always thumbnails without changing the saved option. Passes in the test client with two
  clients (user checked; DLL SHA256 `D4FE375B...0968FE17`, not released or zipped).

## 2026-12-06: compact rows, backtick, DLL paths
- Compact rows no longer show the grey package name after the title (as in the stock window; the code is commented out
  in `MakeRow` to reuse elsewhere, e.g. thumbnail captions). Search still matches the package name.
- The search box drops `` ` `` and `~` (the console key). The DLL holds no local paths (`/d1trimfile` in the build kit).
- User: all tests looked good (two test clients, 120 s vote, DLL SHA256 `4D47FC74...EB194A14`; not released). Not
  done: clipping of long thumbnail captions, long compact titles against the star. One client crashed at startup in
  the Slate loading thread when two clients were launched 7 s apart (engine DLLs in the stack; not seen again).
  Tripwire clean after all four client runs, install hashes identical.

## Release 0.2.2 (2026-12-06)
- `build/release/EnhancedMapVote-0.2.2.zip` (zip SHA256 `78B556A8...A06A5FE6A1F`, DLL `4D47FC74...EB194A14`, the DLL
  that passed the test). Pushed to the plugin repo with tag `v0.2.2` and a GitHub release (user asked).

## Release 0.2.3 (2026-12-06)
- Chat panel leaves out the server MOTD (`CHAT_MOTD`, and any message with `<UT.` markup); the hub MOTD showed raw
  markup there. User confirmed clean on a live hub with the DLL below. `build/release/EnhancedMapVote-0.2.3.zip` (zip
  SHA256 `4F1A5C22...B9769273`, DLL `5A25E63A...FDA1E1413`). Tag `v0.2.3`, GitHub release (user asked).

## Release 0.2.4 (2026-12-09)
- Review fixes (`docs/review-fixes-findings.md`), passed in the test client and on a hub (user). The temporary log
  lines were removed after the hub test; that build passed the static checks and offline tests, and the user has since
  run it and reports it works (2026-12-10).
  `build/release/EnhancedMapVote-0.2.4.zip` (zip SHA256 `FEAE033F...252A39FA`, DLL `A593C0E1...E3FE6D98`).
  Tag `v0.2.4`, GitHub release (user asked).

## Thumbnails for maps the player does not have [proof of concept passed 2026-12-10; branch `thumbnails`]

Goal (user, 2026-12-10): show a map's picture even without its pak, by shipping pictures with the plugin.

**Review fixes, plan and progress: `docs/thumbnail_fixes.md`** (done 2026-12-10, passed in the test client).

**Picture width: 384 px** (user, 2026-12-10, after seeing them in the test client: "they look good"). The extractor's
default; the three samples are about 29% smaller than at 512, so about 25 MB for 255 maps.

- **Extract:** `tools/extract_thumbnails.py <folder of paks>` writes `<MapName>.png`, 512 wide. Four test maps: three
  extracted; DM-Erase_B9 has no screenshot set.
- **Show:** `Thumbnails.cpp` loads `Plugins/EnhancedMapVote/Thumbnails/<MapName>.png` when the game has no screenshot.
  DLL SHA256 `91246E42...`, in `build/stage-thumbnails` and the test client copy.
- [done] Test client without the four maps (client `20261210-200047`, server `emv-thumb1`): the user's screenshot shows
  Genku, FaceMash and TomBennett with their pictures and Erase B9 as a name tile; the log shows three
  `thumbnail from file` lines.
- [done] The game's screenshot wins over ours (client `20261210-200525`): with a striped fake `DM-Chill.png` installed,
  the user's screenshot shows the real Chill picture and the log never loaded the fake.
- [todo] Collect the hub's maps and extract all of them; put `Thumbnails/` into the release zip (`release/make_zip.py`
  does not yet); decide PNG or JPG (PNG is about 35 MB for 255 maps by the three samples; JPG would need our own
  decoding, since Slate's file loader reads only PNG).

## Release 0.3.0 (2026-12-10, pre-release, from branch `thumbnails`)
- Thumbnails for maps the player lacks: 329 pictures extracted by the user from their server's paks, all accepted by the
  plugin's PNG check. `build/release/EnhancedMapVote-0.3.0.zip` (zip SHA256 `4A0A70F2...D4755EE`, DLL
  `8DE18760...B949EAE5`). Scanned for personal data before upload.
- This build was not run in a game; the same source (before the version change) passed in the test client with 3
  pictures. [next] The user tests it on their hub; watch for a stutter at the first vote.

## After 0.3.0 (2026-12-10, branch `thumbnails`, not released)
- Map names off-white `#EBE7DC` in tiles and compact rows (user chose it from mockups). Seen in the test client
  (user: "looks good").
- **Chat stopped following** (user, testing 0.3.0). Cause: a new line is measured as one row until drawn, so a wrapped
  line left the view short of the end, which the next line took for the player having scrolled up. Now only the
  player's own scrolling stops it (`Rules::FChatFollow`). [done] Passed in the test client with a scripted chat of long
  messages (user: following, staying put when scrolled up, and following again all looked good).
- **Window opened 2.5 to 2.8 s late** (user; timed from their game log, the same before thumbnails existed). Cause:
  it waited for all 255 maps to arrive. It now opens at once and fills in. Not yet run in game (the test server has
  too few maps to show it); the log says how many maps were there at opening and when the rest arrived.
- Thumbnail loading cost 0.7 s for 184 pictures at the first vote. Not changed on its own: with maps arriving in
  batches it should be spread out; check the log after the next hub test.
- Test run 2026-12-10 (server `emv-fix1`, client `20261210-224355`, DLL `9A25C77D`): two votes, our window 1 to 2 ms
  after the vote started, with all 22 maps already there, so the slow-arrival case was **not** exercised. The wait
  before any vote menu is the stock end-of-match sequence (53 s with a bot, 43 s without). Installed game unchanged.
- Version stays 0.3.0 in the source: the user is not done with this version yet; no new release built.

## Release 0.3.1 (2026-12-10, from `main`)
- Favorite button: a star on a gold button at 65% (user chose it from mockups), replaces the asterisk. Two pictures
  ship in `Icons/`. Passed in the test client, thumbnails and compact list (user: "looks good").
- First release marked Latest since 0.2.4; also holds everything under "After 0.3.0". `thumbnails` merged into `main`.
- The released DLL (rebuilt after the version change) was not run in a game.
