// EnhancedMapVote, stage 2: the replacement vote window.
//
// During a stock map vote the stock dialog stays open underneath (it keeps UT's UI input mode and mouse cursor);
// our window is laid over it in the game viewport. Votes are the stock RegisterVote, so they count exactly like
// votes cast in the stock window, and players without the plugin are unaffected. Close removes our layer and leaves
// the stock window; when the player opens the stock window again (MAP VOTE in the menu), ours comes back over it.

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "MapVoteGame.h"
#include "SMapVoteWindow.h"
#include "ChatFeed.h"
#include "PlayerList.h"
#include "StockDialog.h"
#include "Rules.h"

DECLARE_LOG_CATEGORY_EXTERN(LogEnhancedMapVote, Log, All);
DEFINE_LOG_CATEGORY(LogEnhancedMapVote);

using namespace MapVoteGame;

namespace
{
	// Inside UT's container: above the stock vote window (200), below message boxes (255), the login window (500) and
	// notices (10000).
	const int32 WindowZOrder = 210;

	void SelfTestSearch()
	{
		struct FCase { const TCHAR* Query; const TCHAR* Title; const TCHAR* Short; int32 Expected; };
		const FCase Cases[] = {
			{ TEXT(""), TEXT("Chill"), TEXT("DM-Chill"), 0 },
			{ TEXT("chi"), TEXT("Chill"), TEXT("DM-Chill"), 1 },
			{ TEXT("dm-ch"), TEXT("Chill"), TEXT("DM-Chill"), 1 },
			{ TEXT("tower"), TEXT("The Bio Tower"), TEXT("DM-BioTower"), 2 },
			{ TEXT("fce"), TEXT("Face"), TEXT("CTF-Face"), 3 },
			{ TEXT("xyz"), TEXT("Chill"), TEXT("DM-Chill"), -1 },
		};
		int32 Failures = 0;
		for (const FCase& C : Cases)
		{
			const int32 Got = SMapVoteWindow::MatchTier(SMapVoteWindow::Normalize(C.Query), C.Title, C.Short);
			if (Got != C.Expected)
			{
				++Failures;
				UE_LOG(LogEnhancedMapVote, Warning, TEXT("search self-test: '%s' vs %s gave %d, expected %d"), C.Query, C.Title, Got, C.Expected);
			}
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("search self-test: %d of %d passed"), (int32)ARRAY_COUNT(Cases) - Failures, (int32)ARRAY_COUNT(Cases));

		TArray<FMapVoteEntry> Maps;
		const TCHAR* const Names[] = { TEXT("Chill"), TEXT("Deck"), TEXT("Orchid") };  // already in title order
		for (const TCHAR* N : Names)
		{
			FMapVoteEntry E;
			E.Title = N;
			E.ShortName = FString(TEXT("DM-")) + N;
			E.Package = FString(TEXT("/Game/")) + N;
			Maps.Add(E);
		}
		TArray<FString> Favorites;
		Favorites.Add(TEXT("/Game/Orchid"));
		auto Order = [&](const TCHAR* Query)
		{
			FString Out;
			for (const FMapVoteEntry* E : SMapVoteWindow::Rank(Maps, SMapVoteWindow::Normalize(Query), Favorites))
			{
				Out += E->Title + TEXT(" ");
			}
			return Out.TrimTrailing();
		};
		// no search: the starred map leads; searching: a better match still comes before a starred weaker one
		const bool bOrderOk = Order(TEXT("")) == TEXT("Orchid Chill Deck") && Order(TEXT("ch")) == TEXT("Chill Orchid");
		UE_LOG(LogEnhancedMapVote, Log, TEXT("favorite order self-test: %s; scale at 1080/1440/2160: %.2f %.2f %.2f"), bOrderOk ? TEXT("passed") : TEXT("FAILED"),
			Rules::ScaleForHeight(1080.0f), Rules::ScaleForHeight(1440.0f), Rules::ScaleForHeight(2160.0f));
	}
}

class FEnhancedMapVoteModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		UE_LOG(LogEnhancedMapVote, Log, TEXT("EnhancedMapVote loaded (full screen window, chat column, player list)"));
		bExportsOk = ResolveExports();
		bChatExportsOk = ResolveChatExports();
		SelfTestSearch();
		FChatFeed::SelfTest();
		PlayerList::SelfTest();
		Chat.OnLine = FOnChatLine::CreateRaw(this, &FEnhancedMapVoteModule::OnChatLine);
		TickHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FEnhancedMapVoteModule::Tick), 0.25f);
	}

	virtual void ShutdownModule() override
	{
		FTicker::GetCoreTicker().RemoveTicker(TickHandle);
		CloseWindow();
		Chat.Unsubscribe();
	}

private:
	enum class EPending { None, Close };

	bool Tick(float DeltaTime)
	{
		if (!bStructsChecked && FindNativeClass(TEXT("UTGameState")))
		{
			bStructsChecked = true;
			bStructsOk = CheckStructSizes();
			bMatchFieldsOk = CheckMatchProperties();
			PlayerList::CheckFields();
			UE_LOG(LogEnhancedMapVote, Log, TEXT("window %s"), bExportsOk && bStructsOk && bMatchFieldsOk ? TEXT("enabled") :
				TEXT("DISABLED for this session (the stock vote window stays)"));
		}

		const FLiveMatch Match = Finder.Find();

		// listen to the chat all session, so the window opens with what was said before the vote
		if (bExportsOk && bChatExportsOk && bStructsOk && !Chat.IsSubscribed() && Match.LocalPlayer)
		{
			Chat.Subscribe(Match.LocalPlayer);
		}

		UObject* GameState = Match.GameState;
		const FName MatchState = ReadName(GameState, TEXT("MatchState"));
		if (MatchState != LastMatchState)
		{
			LastMatchState = MatchState;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("match state %s"), *MatchState.ToString());
		}
		if (!GameState || MatchState != FName(TEXT("MapVoteHappening")))
		{
			CloseWindow();
			bDismissed = false;
			MyVote.Empty();
			return true;
		}
		if (!bExportsOk || !bStructsOk || !bMatchFieldsOk)
		{
			return true;
		}

		if (Pending == EPending::Close)
		{
			Pending = EPending::None;
			CloseWindow();
			bDismissed = true;
			bStockWasOpen = true;  // so only a window that goes away and comes back reopens ours
			bStockLogged = false;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("closed by the player (the stock window stays)"));
			return true;
		}
		if (bDismissed)
		{
			WatchStockWindow();
		}

		const TArray<UObject*> List = ReadObjectArray(GameState, TEXT("MapVoteList"));
		const int32 Expected = ReadInt(GameState, TEXT("MapVoteListCount"));
		// With many maps the list takes a few seconds to arrive. Open as soon as the server says there is one, and fill
		// it in as the maps come, as the stock window does.
		const bool bHasList = Expected > 0 || List.Num() > 0;

		// without a controller in the live world (possible during a replay) we do not open, but an open window stays
		const bool bOpening = !Window.IsValid() && !bDismissed && bHasList && Match.PlayerState && !IsSpectator(Match.PlayerState);
		if (bOpening)
		{
			OpenWindow(Match.LocalPlayer, GameState);
		}
		if (Window.IsValid())
		{
			TArray<FMapVoteEntry> Entries;
			for (UObject* Info : List)
			{
				if (!Info)
				{
					continue;  // not arrived yet, or removed for the final round
				}
				FMapVoteEntry E;
				E.Info = Info;
				E.Title = ReadString(Info, TEXT("Title"));
				E.Package = ReadString(Info, TEXT("MapPackageName"));
				int32 Slash;
				E.ShortName = E.Package.FindLastChar(TEXT('/'), Slash) ? E.Package.Mid(Slash + 1) : E.Package;
				if (E.Title.IsEmpty())
				{
					E.Title = E.ShortName;
				}
				E.Votes = FMath::Max(ReadInt(Info, TEXT("VoteCount")), 0);
				E.Screenshot = ReadObject(Info, TEXT("MapScreenshot"));
				E.ScreenshotRef = ReadString(Info, TEXT("MapScreenshotReference"));
				Entries.Add(E);
			}
			Window->Update(Entries, ReadInt(GameState, TEXT("VoteTimer")), MyVote);
			LogMapsArriving(bOpening, Entries.Num(), Expected);
			Window->SetChatState(bChatExportsOk && Chat.IsSubscribed() && Chat.IsHealthy(), ReadBool(GameState, TEXT("bTeamGame")));
			if (Match.PlayerState)
			{
				const TArray<FPlayerRow> Players = PlayerList::Read(GameState, Match.PlayerState);
				if (Window->SetPlayers(Players))
				{
					LogPlayerCounts(Players);
				}
			}
		}
		return true;
	}

	// how long the list took to arrive, for judging how soon the window is usable
	void LogMapsArriving(bool bJustOpened, int32 Arrived, int32 Expected)
	{
		if (bJustOpened)
		{
			OpenedAt = FPlatformTime::Seconds();
			bMapsArriving = Arrived < Expected;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("%d of %d maps there when the window opened"), Arrived, Expected);
		}
		else if (bMapsArriving && Arrived >= Expected)
		{
			bMapsArriving = false;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("all %d maps there %.1f s after the window opened"), Arrived,
				FPlatformTime::Seconds() - OpenedAt);
		}
	}

	// While ours is closed: the stock window going from absent to present means the player asked for the vote again.
	// If the search never finds it, ours simply stays closed.
	void WatchStockWindow()
	{
		int32 Searched = 0;
		const bool bOpen = StockDialog::IsMapVoteOpen(Searched);
		if (!bStockLogged || bOpen != bStockWasOpen)
		{
			bStockLogged = true;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("stock vote window %s (%d widgets searched)"), bOpen ? TEXT("open") : TEXT("not open"), Searched);
		}
		if (bOpen && !bStockWasOpen)
		{
			bDismissed = false;
			UE_LOG(LogEnhancedMapVote, Log, TEXT("stock vote window opened again by the player"));
		}
		bStockWasOpen = bOpen;
	}

	bool IsSpectator(UObject* PlayerState)
	{
		return ReadBool(PlayerState, TEXT("bOnlySpectator"));
	}

	// counts only: names stay out of the log
	void LogPlayerCounts(const TArray<FPlayerRow>& Players)
	{
		int32 Admins = 0, Spectators = 0, Bots = 0;
		for (const FPlayerRow& Row : Players)
		{
			Admins += Row.bAdmin ? 1 : 0;
			Spectators += Row.bSpectator ? 1 : 0;
			Bots += Row.bBot ? 1 : 0;
		}
		UE_LOG(LogEnhancedMapVote, Log, TEXT("player list: %d shown (%d admin, %d spectator, %d bot)"), Players.Num(), Admins,
			Spectators, Bots);
	}

	void OnChatLine(const FChatLine& Line)
	{
		if (Window.IsValid())
		{
			Window->AddChatLine(Line);
		}
	}

	// The same stock calls the stock chat box makes on Enter: Say and TeamSay on the player controller. The game
	// applies its own length limit and spam check, and sends the usual server call.
	void OnChat(const FString& Text, bool bTeam)
	{
		const FLiveMatch Match = Finder.Find();
		const TCHAR* const Function = bTeam ? TEXT("TeamSay") : TEXT("Say");
		if (!Match.Controller)
		{
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("chat line not sent: no player controller in the live match"));
		}
		else if (CallStringFunction(Match.Controller, Function, Text))
		{
			UE_LOG(LogEnhancedMapVote, Log, TEXT("chat line passed to %s (%d characters)"), Function, Text.Len());
		}
		else
		{
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("chat line not sent: %s not available"), Function);
		}
	}

	void OpenWindow(UObject* LocalPlayer, UObject* GameState)
	{
		UObject* Viewport = ReadObject(LocalPlayer, TEXT("ViewportClient"));
		if (!IsUTViewport(Viewport))
		{
			return;
		}
		SAssignNew(Window, SMapVoteWindow)
			.OnVote(FOnMapVoteChosen::CreateRaw(this, &FEnhancedMapVoteModule::OnVote))
			.OnClose(FSimpleDelegate::CreateRaw(this, &FEnhancedMapVoteModule::OnClose))
			.OnChat(FOnMapVoteChat::CreateRaw(this, &FEnhancedMapVoteModule::OnChat))
			.ConsoleOpen(FIsConsoleOpen::CreateRaw(this, &FEnhancedMapVoteModule::ConsoleOpen));
		Window->SetChatHistory(Chat.GetLines());
		ViewportClient = Viewport;
		OpenMapVote(LocalPlayer, GameState);  // the stock dialog underneath keeps UT's UI mode and cursor; no-op if open
		AddViewportWidgetContent(Viewport, Window.ToSharedRef(), WindowZOrder);
		Window->FocusSearch();
		UE_LOG(LogEnhancedMapVote, Log, TEXT("window opened over the stock vote window"));
	}

	void CloseWindow()
	{
		if (Window.IsValid())
		{
			if (UObject* Viewport = ViewportClient.Get())
			{
				RemoveViewportWidgetContent(Viewport, Window.ToSharedRef());
			}
			Window.Reset();
			UE_LOG(LogEnhancedMapVote, Log, TEXT("window removed"));
		}
	}

	void OnVote(const FString& Package)
	{
		const FLiveMatch Match = Finder.Find();
		if (!Match.PlayerState)
		{
			UE_LOG(LogEnhancedMapVote, Warning, TEXT("vote for %s not cast: no player controller in the live match"), *Package);
			return;
		}
		for (UObject* Info : ReadObjectArray(Match.GameState, TEXT("MapVoteList")))
		{
			if (Info && ReadString(Info, TEXT("MapPackageName")) == Package)
			{
				RegisterVote(Match.PlayerState, Info);
				MyVote = Package;
				UE_LOG(LogEnhancedMapVote, Log, TEXT("voted for %s"), *Package);
				return;
			}
		}
		UE_LOG(LogEnhancedMapVote, Warning, TEXT("vote for %s not cast: map no longer in the list"), *Package);
	}

	void OnClose() { Pending = EPending::Close; }

	bool ConsoleOpen() { return IsConsoleOpen(ViewportClient.Get()); }

	FDelegateHandle TickHandle;
	TSharedPtr<SMapVoteWindow> Window;
	TWeakObjectPtr<UObject> ViewportClient;
	FName LastMatchState;
	FString MyVote;
	EPending Pending = EPending::None;
	FChatFeed Chat;
	FMatchFinder Finder;
	bool bMatchFieldsOk = false;
	bool bExportsOk = false;
	bool bChatExportsOk = false;
	bool bStructsChecked = false;
	bool bStructsOk = false;
	bool bDismissed = false;
	bool bStockWasOpen = false;  // the two stock flags matter only while bDismissed
	bool bStockLogged = false;
	bool bMapsArriving = false;
	double OpenedAt = 0.0;
};

IMPLEMENT_MODULE(FEnhancedMapVoteModule, EnhancedMapVote)
