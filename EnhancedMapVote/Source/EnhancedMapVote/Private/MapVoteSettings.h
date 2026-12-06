// The player's saved options. Same place and method NetcodePlus uses for its F5 options: GConfig into the
// player's generated Mod.ini (Documents/UnrealTournament/Saved/Config/Mod.ini), our own section.
#pragma once

#include "CoreMinimal.h"

struct FMapVoteSettings
{
	bool bThumbnails = true;   // default view when nothing is saved yet
	bool bShowChat = true;
	TArray<FString> Favorites;  // full map package paths; maps the current server lacks are kept

	static FMapVoteSettings Load();
	void Save() const;
};
