#include "PlayerList.h"
#include "MapVoteGame.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);

namespace PlayerList
{
	TArray<FPlayerRow> Read(UObject* GameState, UObject* MyPlayerState)
	{
		TArray<FPlayerRow> Rows;
		for (UObject* State : MapVoteGame::ReadObjectArray(GameState, TEXT("PlayerArray")))
		{
			// bIsDemoRecording: the hidden spectator that records an instant replay, not a person
			if (!State || State->IsPendingKill() || MapVoteGame::ReadBool(State, TEXT("bIsInactive"))
				|| MapVoteGame::ReadBool(State, TEXT("bIsDemoRecording")))
			{
				continue;
			}
			FPlayerRow Row;
			Row.bBot = MapVoteGame::ReadBool(State, TEXT("bIsABot"));
			if (Row.bBot && !bShowBotsInPlayerList)
			{
				continue;
			}
			Row.Name = MapVoteGame::ReadString(State, TEXT("PlayerName"));
			if (Row.Name.IsEmpty())
			{
				continue;  // still arriving
			}
			if (UObject* Team = MapVoteGame::ReadObject(State, TEXT("Team")))
			{
				Row.TeamNum = MapVoteGame::ReadByte(Team, TEXT("TeamIndex"));
			}
			Row.bAdmin = MapVoteGame::ReadBool(State, TEXT("bIsRconAdmin"));
			Row.bSpectator = MapVoteGame::ReadBool(State, TEXT("bOnlySpectator"));
			Row.bMine = State == MyPlayerState;
			Rows.Add(Row);
		}
		Sort(Rows);
		return Rows;
	}

	void Sort(TArray<FPlayerRow>& Rows)
	{
		Rows.Sort([](const FPlayerRow& A, const FPlayerRow& B)
		{
			const int32 GroupA = A.bSpectator ? 256 : A.TeamNum;
			const int32 GroupB = B.bSpectator ? 256 : B.TeamNum;
			return GroupA != GroupB ? GroupA < GroupB : A.Name.Compare(B.Name, ESearchCase::IgnoreCase) < 0;
		});
	}

	FString Tags(const FPlayerRow& Row)
	{
		FString Out = Row.bAdmin ? TEXT("(admin)") : TEXT("");
		if (Row.bSpectator)
		{
			Out += Out.IsEmpty() ? TEXT("(spec)") : TEXT(" (spec)");
		}
		return Out;
	}

	FString Heading(const FPlayerRow& Row, bool bTeamGame)
	{
		if (Row.bSpectator)
		{
			return TEXT("SPECTATORS");
		}
		if (!bTeamGame)
		{
			return FString();
		}
		switch (Row.TeamNum)
		{
		case 0: return TEXT("RED");
		case 1: return TEXT("BLUE");
		case 2: return TEXT("GREEN");  // UT's team order
		case 3: return TEXT("GOLD");
		default: return TEXT("NO TEAM");
		}
	}

	void CheckFields()
	{
		struct FField { const TCHAR* Class; const TCHAR* Property; };
		const FField Fields[] = {
			{ TEXT("UTGameState"), TEXT("PlayerArray") },
			{ TEXT("UTPlayerState"), TEXT("PlayerName") },
			{ TEXT("UTPlayerState"), TEXT("Team") },
			{ TEXT("UTPlayerState"), TEXT("bIsRconAdmin") },
			{ TEXT("UTPlayerState"), TEXT("bOnlySpectator") },
			{ TEXT("UTPlayerState"), TEXT("bIsInactive") },
			{ TEXT("UTPlayerState"), TEXT("bIsDemoRecording") },
			{ TEXT("UTPlayerState"), TEXT("bIsABot") },
			{ TEXT("UTTeamInfo"), TEXT("TeamIndex") },
		};
		int32 Found = 0;
		for (const FField& F : Fields)
		{
			if (MapVoteGame::HasProperty(MapVoteGame::FindNativeClass(F.Class), F.Property))
			{
				++Found;
			}
			else
			{
				UE_LOG(LogEnhancedMapVote, Warning, TEXT("player list: field %s.%s not found"), F.Class, F.Property);
			}
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("player list fields: %d of %d found"), Found, (int32)ARRAY_COUNT(Fields));
	}

	void SelfTest()
	{
		auto Make = [](const TCHAR* Name, uint8 TeamNum, bool bAdmin, bool bSpectator)
		{
			FPlayerRow Row;
			Row.Name = Name;
			Row.TeamNum = TeamNum;
			Row.bAdmin = bAdmin;
			Row.bSpectator = bSpectator;
			return Row;
		};
		const bool bTags = Tags(Make(TEXT("Bob"), 255, false, false)) == TEXT("")
			&& Tags(Make(TEXT("Bob"), 255, true, false)) == TEXT("(admin)")
			&& Tags(Make(TEXT("Bob"), 255, false, true)) == TEXT("(spec)")
			&& Tags(Make(TEXT("Bob"), 255, true, true)) == TEXT("(admin) (spec)");
		const bool bHeadings = Heading(Make(TEXT("Bob"), 0, false, false), true) == TEXT("RED")
			&& Heading(Make(TEXT("Bob"), 1, false, false), true) == TEXT("BLUE")
			&& Heading(Make(TEXT("Bob"), 255, false, false), true) == TEXT("NO TEAM")
			&& Heading(Make(TEXT("Bob"), 255, false, false), false) == TEXT("")
			&& Heading(Make(TEXT("Bob"), 255, false, true), false) == TEXT("SPECTATORS");

		TArray<FPlayerRow> Rows;
		Rows.Add(Make(TEXT("Abe"), 255, false, true));
		Rows.Add(Make(TEXT("zed"), 0, false, false));
		Rows.Add(Make(TEXT("Cat"), 1, false, false));
		Rows.Add(Make(TEXT("Amy"), 1, true, false));
		Rows.Add(Make(TEXT("Bob"), 0, false, false));
		Sort(Rows);
		FString Order;
		for (const FPlayerRow& Row : Rows)
		{
			Order += Row.Name + TEXT(" ");
		}
		const bool bOrder = Order.TrimTrailing() == TEXT("Bob zed Amy Cat Abe");
		UE_LOG(LogEnhancedMapVote, Log, TEXT("player list self-test: tags %s, headings %s, order %s; bots %s"),
			bTags ? TEXT("passed") : TEXT("FAILED"), bHeadings ? TEXT("passed") : TEXT("FAILED"),
			bOrder ? TEXT("passed") : TEXT("FAILED"), bShowBotsInPlayerList ? TEXT("shown") : TEXT("hidden"));
	}
}
