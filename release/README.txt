MapVotePlus 0.1 (test release)
==============================

A replacement for the end-of-match map vote window in Unreal Tournament 4.

  * Search box: type part of a map name. Capitals and punctuation do not matter, and
    letters in order also match (for example "fce" finds Face).
  * Maps that already have votes are listed at the top, with their vote counts.
  * Compact list, or thumbnails (button next to the search box).
  * "Classic vote" shows the normal window. "Close" closes the vote window; open it
    again from the game menu with MAP VOTE (you then get the normal window).

It runs only on your own computer. The server needs nothing. Your vote is sent the
normal way and counts the same as everyone else's. Players without the plugin keep the
normal window.


Requirements
------------
Unreal Tournament 4 for Windows, 64-bit, build 3525360. It was not made for any other
build.


Install
-------
1. Close the game.
2. Unzip into the Plugins folder of the game. With a default installation that is:

       C:\Program Files\UnrealTournament\UnrealTournament\Plugins\

   Windows may ask for administrator permission.
3. Check that this file now exists:

       ...\UnrealTournament\Plugins\MapVotePlus\MapVotePlus.uplugin

4. Start the game. The new window appears at the next map vote.


Remove
------
Close the game and delete the MapVotePlus folder from the Plugins folder.


Before you install
------------------
* This is a program file (DLL) that runs inside the game. Install it only if you trust
  where you got it. Compare the checksum below.
* It is a test release. So far it was tried only in a separate test copy of the game,
  against a local test server with the stock deathmatch maps. Not yet tried: a real hub,
  very long map lists, maps you have not downloaded, and spectating.


Checksum
--------
SHA256 of Binaries\Win64\UE4-MapVotePlus-Win64-Shipping.dll:

    @DLL_SHA256@

To check it, run this in PowerShell, with your own path:

    Get-FileHash "C:\Program Files\UnrealTournament\UnrealTournament\Plugins\MapVotePlus\Binaries\Win64\UE4-MapVotePlus-Win64-Shipping.dll"


Reporting problems
------------------
Say what you did, what you saw, and send a screenshot if you can. The game log is in
Documents\UnrealTournament\Saved\Logs\UnrealTournament.log; its MapVotePlus lines are
the useful ones. The log can hold personal details, so share it only with someone you
trust.
