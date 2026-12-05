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
			if (!State || State->IsPendingKill() || MapVoteGame::ReadBool(State, TEXT("bIsInactive")))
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

	FString Label(const FPlayerRow& Row)
	{
		FString Out = Row.Name;
		if (Row.bAdmin)
		{
			Out += TEXT(" (admin)");
		}
		if (Row.bSpectator)
		{
			Out += TEXT(" (spec)");
		}
		return Out;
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
		const bool bLabels = Label(Make(TEXT("Bob"), 255, false, false)) == TEXT("Bob")
			&& Label(Make(TEXT("Bob"), 255, true, false)) == TEXT("Bob (admin)")
			&& Label(Make(TEXT("Bob"), 255, false, true)) == TEXT("Bob (spec)")
			&& Label(Make(TEXT("Bob"), 255, true, true)) == TEXT("Bob (admin) (spec)");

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
		UE_LOG(LogEnhancedMapVote, Log, TEXT("player list self-test: labels %s, order %s; bots %s"),
			bLabels ? TEXT("passed") : TEXT("FAILED"), bOrder ? TEXT("passed") : TEXT("FAILED"),
			bShowBotsInPlayerList ? TEXT("shown") : TEXT("hidden"));
	}
}
