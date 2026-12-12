EnhancedMapVote 0.3.1
=====================

A replacement for the end-of-match map vote window in Unreal Tournament 4. It has a
search box, favorite maps and map pictures. It runs only on your own computer, and the
server needs nothing. Your vote is sent the normal way and counts the same as everyone
else's. Players without the plugin keep the normal window.


Search
------
A hub can have hundreds of maps. The search box at the top finds a map as you type.

  * Type any part of a map name. The list narrows with each letter.
  * Capitals and punctuation do not matter.
  * Letters in order also match. For example, "fce" finds Face.
  * The results come in three groups: names that start with what you typed, names that
    contain it, and names that have your letters in order. Each group is in alphabetical
    order, and your favorites come first inside each group.
  * The console key (the backtick) does not type into the box.


Favorites
---------
Click the star on a map to make it a favorite. A favorite has a gold star button, and
the other maps have a dim one. Your favorites are listed first, also in the search
results. They are saved, so they are there at the next vote and the next game. A
favorite is kept even when the server does not have that map.


Thumbnails
----------
The window shows a picture for each map. The button next to the search box switches to
a compact list in columns. Your choice is saved.

  * Maps that have votes are listed at the top, with their pictures and vote counts.
  * Pictures for maps you have not downloaded: the zip includes pictures of many
    community maps. If you have a map, its own picture is shown.
  * In the final round, when only three maps remain, the window always shows pictures.


More features
-------------
  * Sized to your resolution. It fills a 16:9 screen, and other screen shapes keep a
    free strip below or to the right.
  * Chat on the right: the recent chat, and a box to type in (press Enter). In team
    games a "Team" button sends to your team only. Names are in team colors, or green
    without teams. The server's welcome text (MOTD) is not shown here.
  * A player list next to the chat, grouped by team in team games, with (admin) and
    (spec) marks.
  * "Hide chat" hides the chat and the player list, gives the space to the maps, and
    counts new chat lines.
  * "Close" or the Escape key shows the normal window instead.
  * The MAP VOTE button in the game menu brings this window back, over the normal one.

Requirements
------------
Unreal Tournament 4 for Windows, 64-bit, build 3525360. It was not made for any other
build.


Install
-------
1. Close the game. If you have an earlier version, let the new files replace the old ones.
2. Unzip into the Plugins folder of the game. With a default installation that is:

       C:\Program Files\UnrealTournament\UnrealTournament\Plugins\

   Windows can ask for administrator permission.
3. Check that this file now exists:

       ...\UnrealTournament\Plugins\EnhancedMapVote\EnhancedMapVote.uplugin

4. Start the game. The new window appears at the next map vote.


Saved options
-------------
They are in your own Documents\UnrealTournament\Saved\Config\Mod.ini,
in the [EnhancedMapVote] section.


Remove
------
Close the game and delete the EnhancedMapVote folder from the Plugins folder.


Before you install
------------------
* This is a program file (DLL) that runs inside the game. Install it only if you trust
  where you got it. Compare the checksum below.
* It was tried in a test copy of the game and on a hub. Not yet tried much:
  spectating, full servers, many screen shapes, and long play sessions.


Checksum
--------
SHA256 of Binaries\Win64\UE4-EnhancedMapVote-Win64-Shipping.dll:

    @DLL_SHA256@

To check it, run this in PowerShell, with your own path:

    Get-FileHash "C:\Program Files\UnrealTournament\UnrealTournament\Plugins\EnhancedMapVote\Binaries\Win64\UE4-EnhancedMapVote-Win64-Shipping.dll"


Reporting problems
------------------
Say what you did, what you saw, and send a screenshot if you can. The game log is in
Documents\UnrealTournament\Saved\Logs\UnrealTournament.log. Its EnhancedMapVote lines are
the useful ones. The log can hold personal details, so share it only with someone you
trust.
