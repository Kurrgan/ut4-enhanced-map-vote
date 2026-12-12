# EnhancedMapVote

EnhancedMapVote is a plugin for Unreal Tournament 4. It replaces the map vote window at the end of a match with a
window that has a search box, favorite maps and map pictures. It runs only on your computer, and the server does not
need it. It sends your vote the same way as the original window, so each vote has the same weight. Players without the
plugin continue to see the original window.

![The EnhancedMapVote window at 1080p: a search box, map pictures with vote counts, favorite stars, chat and a player list](docs/images/map-vote.png)

## Search

A hub can have hundreds of maps, and scrolling through them is slow. The search box at the top finds a map as you type.

- Type any part of a map name. The list narrows with each letter.
- Capitals and punctuation do not matter.
- Letters in order also match. For example, `fce` finds Face.
- The results come in three groups: names that start with what you typed, names that contain it, and names that have
  your letters in order. Each group is in alphabetical order, and your favorite maps come first inside each group.
- The console key (the backtick) does not type into the box, so you can still open the console.

## Favorites

Click the star on a map to make it a favorite. A favorite has a gold star button, and the other maps have a dim one.
Your favorites are listed first, and they stay first in the search results. The plugin saves them, so they are still
there at the next vote and the next game. It keeps a favorite even when the server you are on does not have that map.

## Thumbnails

The window shows a picture for each map. You can switch to a compact list in columns with the button next to the search
box. The window remembers your choice.

- Maps that have votes appear at the top with their pictures and vote counts.
- If you have not downloaded a map, the window still shows its picture. The release zip includes pictures of many
  community maps (329 in the current zip), in the `Thumbnails` folder. If you have the map, the window shows the map's
  own picture.
- In the final round, when only three maps remain, the window always shows the pictures.

## More features

- The window changes its size with your screen resolution. It fills a 16:9 screen. On other screen shapes, a strip
  stays free below it or to the right of it.
- A chat column shows the recent chat and has a box to type in. In team games, a `Team` button sends a line to your
  team only.
- Player names are in the color of their team, or green in games without teams.
- A player list next to the chat is grouped by team in team games. It adds `(admin)` to a server administrator and
  `(spec)` to a spectator.
- The `Hide chat` button hides the chat and the player list and gives the space to the maps. While chat is hidden, the
  button counts the new lines.
- The `Close` button and the Escape key show the original window instead.
- The `MAP VOTE` button in the game menu brings the plugin window back, over the original one.

The plugin saves your view and your favorite maps in the `[EnhancedMapVote]` section of this file:
`Documents\UnrealTournament\Saved\Config\Mod.ini`.

## Install

The plugin works only with Windows 64-bit and game build 3525360.

The plugin includes a DLL (a program file) that runs inside the game. Install it only if you trust its source. Some
SHA256 values (file fingerprints) are in the release notes. You can compare them with your files.

1. Close the game.
2. Download the newest zip from the [releases page](../../releases).
3. Extract the zip into the `UnrealTournament\Plugins` folder of the game. The default location is
   `C:\Program Files\UnrealTournament\UnrealTournament\Plugins`.
4. Make sure that the file `Plugins\EnhancedMapVote\EnhancedMapVote.uplugin` exists.
5. Start the game. The window appears at the next map vote.

To remove the plugin, close the game and delete the `Plugins\EnhancedMapVote` folder.

## Status

Version 0.3.1 has these changes since 0.2.4:

- Pictures for maps that you have not downloaded
- Map names in an off-white color that is easier to read
- A star button for favorite maps in place of the `*` button
- The chat keeps following new lines after a long message
- The window no longer waits for the whole map list before it opens

The star button passed a test in a separate copy of the game on 2026-12-10. The earlier opening of the window is not
yet tested with a long map list. [`plan.md`](plan.md) describes how the plugin works.

## License

This repository uses the MIT license. Read [`LICENSE`](LICENSE). The license covers the files in this repository. It
does not cover Unreal Tournament or Unreal Engine.
