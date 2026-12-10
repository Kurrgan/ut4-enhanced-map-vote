// The players shown beside the chat, read from the game state's PlayerArray by reflection. Read only: no game function
// is called and nothing is sent to the server.
#pragma once

#include "CoreMinimal.h"

// Bots are listed (handy on a test server). Set to false to hide them, as the stock list does.
static const bool bShowBotsInPlayerList = true;

struct FPlayerRow
{
	FString Name;
	uint8 TeamNum = 255;      // 255: no team
	bool bAdmin = false;      // logged in as server administrator
	bool bSpectator = false;
	bool bBot = false;
	bool bMine = false;       // the local player
};

namespace PlayerList
{
	// The current players of a UTGameState, in display order. Inactive (disconnected) entries and the replay
	// recorder's spectator are left out.
	TArray<FPlayerRow> Read(UObject* GameState, UObject* MyPlayerState);

	// Players first, by team and then name; spectators last, by name.
	void Sort(TArray<FPlayerRow>& Rows);

	// What follows the name: "(admin)", "(spec)", both, or nothing.
	FString Tags(const FPlayerRow& Row);

	// The group heading a row belongs under: RED, BLUE, GREEN, GOLD or NO TEAM in team games, SPECTATORS in any game,
	// and none for players in a game without teams.
	FString Heading(const FPlayerRow& Row, bool bTeamGame);

	// Logs whether the running game has every field Read() uses. Call once the UT classes exist.
	void CheckFields();

	void SelfTest();
}
