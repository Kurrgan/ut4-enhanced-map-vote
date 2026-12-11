# EnhancedMapVote

EnhancedMapVote is a plugin for Unreal Tournament 4 that replaces the map vote window at the end of a match. It runs
only on your computer, and the server does not need it. It sends your vote the same way as the original window, so
each vote has the same weight. Players without the plugin continue to see the original window.

## Features

- A window that changes its size with your screen resolution. It fills a 16:9 screen. On other screen shapes, a
  strip stays free below it or to the right of it.
- A search box that accepts part of a map name, or some of its letters in order. The console key (the backtick) does
  not type into the box.
- A list of the maps that have votes, with the vote counts
- A view with map pictures (the view that you see first), or a compact list in columns
- In the thumbnail view, the maps that have votes also show as pictures
- Pictures for maps that you have not downloaded, from the `Thumbnails` folder in the release zip. If you have a
  map, the window shows the map's own picture.
- In the final round, the window always shows the view with map pictures
- A `*` button on each map that puts the map at the start of the list
- A chat column with the recent chat and a box to type in. In team games, a `Team` button sends a line to your team
  only.
- Player names in the color of their team, or green in games without teams
- A player list next to the chat, grouped by team in team games. It adds `(admin)` to a server administrator and
  `(spec)` to a spectator.
- A `Hide chat` button that hides the chat and the player list and gives the space to the maps. While chat is
  hidden, the button counts the new lines.
- A `Close` button, and the Escape key, that show the original window instead
- The `MAP VOTE` button in the game menu brings the plugin window back, over the original one

The plugin saves your view and your starred maps in the `[EnhancedMapVote]` section of this file:
`Documents\UnrealTournament\Saved\Config\Mod.ini`.

## Limits

- The game silently drops a chat line that you send too soon after other lines. The original chat box does the same.
  Wait a few seconds and send the line again.
- The chat column sends a line that starts with `/` as chat. It does not run it as a command.
- After you click `Close`, close the original window too before you click `MAP VOTE`. While the original window is
  still open, the button does nothing new, so the plugin window does not come back.
- The plugin works only with Windows 64-bit and game build 3525360.

## Install

The plugin includes a DLL (a program file) that runs inside the game. Install it only if you trust its source. Some
SHA256 values (file fingerprints) are in the release notes. You can compare them with your files.

1. Close the game.
2. Download `EnhancedMapVote-0.2.4.zip` from the [releases page](../../releases).
3. Extract the zip into the `UnrealTournament\Plugins` folder of the game. The default location is
   `C:\Program Files\UnrealTournament\UnrealTournament\Plugins`.
4. Make sure that the file `Plugins\EnhancedMapVote\EnhancedMapVote.uplugin` exists.
5. Start the game. The window appears at the next map vote.

To remove the plugin, close the game and delete the `Plugins\EnhancedMapVote` folder.

## Status

Version 0.2.4 fixes these problems:

- In modes with instant replay, the window sometimes did not open for the vote.
- The window covered the game's message boxes and notices.
- Escape did not close the window.
- While the window was open, the console did not show your command history.
- A player's chat line that held `<UT.` was hidden.
- Some map pictures did not appear when they finished loading late.
- In modes with instant replay, the player list showed an extra spectator named `Player`.
- The plugin searched the game's objects much more often than it needed to.

It passed tests in a separate copy of the game and on a public hub on 2026-12-09. [`plan.md`](plan.md) holds the
work notes.

## Build

The source code is in the `EnhancedMapVote` folder. This repository does not contain the build script. The script is
`tools/ut4sdk/build_plugin.py` in a separate, private repository.

The build needs these items:

- A local copy of the public Unreal Tournament source mirror (an unofficial copy of the source code)
- Visual Studio 2017 with the v140 toolset
- An installed copy of the game

1. Run the build script from the root folder of this repository. Replace `<library>` and `<mirror>` with your folder
   paths.

   ```
   python -B <library>/tools/ut4sdk/build_plugin.py --mirror <mirror> --game "C:\Program Files\UnrealTournament"
       --plugin EnhancedMapVote --out build/stage --deps Core,CoreUObject,SlateCore,Slate,InputCore,Json
   ```

   Type the command on one line.
2. Run `python -B release/make_zip.py`. It writes the zip file to the `build/release` folder.

## License

This repository uses the MIT license. Read [`LICENSE`](LICENSE). The license covers the files in this repository. It
does not cover Unreal Tournament or Unreal Engine.
