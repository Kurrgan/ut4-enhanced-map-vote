EnhancedMapVote 0.2.3 (test release)
====================================

A replacement for the end-of-match map vote window in Unreal Tournament 4.

  * Full screen, sized to your resolution.
  * Search box: type part of a map name. Capitals and punctuation do not matter, and
    letters in order also match (for example "fce" finds Face). The console key (the
    backtick) does not type into the box.
  * Maps that already have votes are listed at the top, with their vote counts. In the
    thumbnail view, these maps show as pictures too.
  * Thumbnails (the first view you see), or compact columns (button next to the search
    box). In the final round, when only three maps remain, the window always shows
    thumbnails. Your saved choice comes back at the next vote.
  * Star the maps you like (the * button): they are listed first.
  * Your view choice and stars are remembered. If you saved the compact list before,
    the window keeps it.
  * Chat on the right: the recent chat, and a box to type in (press Enter). In team
    games a "Team" button sends to your team only. Names are in team colors, or green
    without teams. The server's welcome text (MOTD) is not shown here. "Hide chat" gives
    the space to the maps and counts new lines.
  * A player list next to the chat, grouped by team in team games, with (admin) and
    (spec) marks. It hides with the chat.
  * "Close" shows the normal window instead. To get this window back, close the
    normal one too, then use MAP VOTE in the game menu.

If you send chat lines too quickly, the game drops them without a message (the normal
chat does the same). Wait a few seconds. A line starting with "/" is sent as chat, not
run as a command.

It runs only on your own computer. The server needs nothing. Your vote is sent the
normal way and counts the same as everyone else's. Players without the plugin keep the
normal window.


Requirements
------------
Unreal Tournament 4 for Windows, 64-bit, build 3525360. It was not made for any other
build.


Install
-------
1. Close the game. If you have the earlier test version, delete the folder
   Plugins\MapVotePlus first. With both installed you would get two windows.
   If you have an earlier version, let the new files replace the old ones.
2. Unzip into the Plugins folder of the game. With a default installation that is:

       C:\Program Files\UnrealTournament\UnrealTournament\Plugins\

   Windows may ask for administrator permission.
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
* It is a test release. It was tried in a test copy of the game. An earlier version
  was tried briefly on a hub; the chat, the player list and the new button behavior
  were not. Not yet tried
  much: spectating, full servers, many screen shapes, and long play sessions.


Checksum
--------
SHA256 of Binaries\Win64\UE4-EnhancedMapVote-Win64-Shipping.dll:

    @DLL_SHA256@

To check it, run this in PowerShell, with your own path:

    Get-FileHash "C:\Program Files\UnrealTournament\UnrealTournament\Plugins\EnhancedMapVote\Binaries\Win64\UE4-EnhancedMapVote-Win64-Shipping.dll"


Reporting problems
------------------
Say what you did, what you saw, and send a screenshot if you can. The game log is in
Documents\UnrealTournament\Saved\Logs\UnrealTournament.log; its EnhancedMapVote lines are
the useful ones. The log can hold personal details, so share it only with someone you
trust.
