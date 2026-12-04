# EnhancedMapVote

Client-side C++ plugin for Unreal Tournament 4 (client build 3525360) that replaces the end-of-match map vote
window: full screen, fuzzy search, nominated maps with live counts on top, compact columns or thumbnails, starred maps
first, and a Classic button for the stock window. Votes go through the stock vote, so players without the plugin are unaffected and every vote
counts the same. Nothing is installed on the server.

**Status (2026-12-03):** passes in the isolated test client; the user saw it working on a hub (255 maps, 4K) and is
testing it privately. Not released. The test zip is built with `release/make_zip.py`. Plan and status: [`plan.md`](plan.md).

- Source: `EnhancedMapVote/` (the plugin folder as it is installed).
- Build: the library repo's `tools/ut4sdk/build_plugin.py` (needs the public UT mirror and Visual Studio 2017 with
  the v140 toolset; see the library's `docs/plugin-workflow.md`). Output goes to the git-ignored `build/`.
- Install (once released): unzip so that `<UT>/UnrealTournament/Plugins/EnhancedMapVote/EnhancedMapVote.uplugin` exists;
  remove by deleting that folder.
## License

MIT, see [`LICENSE`](LICENSE). It covers the files in this repository, not Unreal Tournament or Unreal Engine.
